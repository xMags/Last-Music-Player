#include "ui/search/SearchViewModel.h"

#include "core/net/UserMessages.h"

#include <QCollator>
#include <QPointer>
#include <QSet>

#include <algorithm>
#include <utility>

#include "core/db/GroupQueries.h"
#include "core/library/BrowseGroupingPolicy.h"
#include "core/library/RecentSearchStore.h"
#include "core/library/TrackActions.h"
#include "core/library/TrackSearchPolicy.h"
#include "core/model/CatalogSourceKey.h"
#include "core/model/DisplayTitle.h"
#include "core/playback/PlayerController.h"
#include "core/settings/SettingsStore.h"
#include "core/text/StoredTexts.h"
#include "core/catalog/BroadcastSource.h"
#include "core/catalog/CatalogService.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/images/ArtworkList.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/player/CoverSource.h"
#include "ui/tracks/TrackMenuController.h"

namespace lmp::ui {

namespace {

QString songCount(qsizetype count)
{
    return SearchViewModel::tr("%n song(s)", nullptr, static_cast<int>(count));
}

enum class Shape { Square, Round };

// What an online search found, as cards.
QList<CollectionCardModel::Card> cardsOf(const QList<core::catalog::CatalogItem>& items, Shape shape)
{
    QList<CollectionCardModel::Card> cards;
    for (const core::catalog::CatalogItem& item : items) {
        core::Track cover;
        cover.artworkUrl = item.artworkUrl;
        cover.sourceKind = QStringLiteral("remote");
        cards.append({.kind = QStringLiteral("catalog"),
                      .key = item.catalogId,
                      .title = item.title,
                      .subtitle = item.subtitle,
                      .artworkUrl = CoverSource::forTrack(cover).displayUrl(),
                      // As the top result names it, so both draw the same placeholder.
                      .artworkId = core::catalog::resourceTypeName(item.type) + QLatin1Char(':') + item.title,
                      .round = shape == Shape::Round});
    }
    return cards;
}

// A tile that opens a genre of the library, and one that searches for its name.
constexpr QLatin1StringView kGenreKind{"genre"};
constexpr QLatin1StringView kShortcutKind{"shortcut"};

[[nodiscard]] QString tileObjectOf(const QString& genre)
{
    return ArtworkList::shared().genreFor(genre).object;
}

[[nodiscard]] CollectionCardModel::Card genreTile(QLatin1StringView kind, const QString& genre)
{
    return {.kind = kind, .key = genre, .title = genre, .tileObject = tileObjectOf(genre)};
}

[[nodiscard]] bool isWaiting(const core::catalog::OnlineResults& results)
{
    using core::catalog::Progress;

    return results.songs == Progress::Waiting || results.artists == Progress::Waiting
        || results.albums == Progress::Waiting;
}

[[nodiscard]] bool hasFindings(const core::catalog::OnlineResults& results)
{
    return !results.found.songs.isEmpty() || !results.found.artists.isEmpty() || !results.found.albums.isEmpty();
}

} // namespace

SearchViewModel::SearchViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_source(parts.source)
    , m_groups(parts.groups)
    , m_actions(parts.actions)
    , m_player(parts.player)
    , m_settings(parts.settings)
    , m_trackMenu(parts.trackMenu)
    , m_navigator(parts.navigator)
    , m_accountLibrary(std::move(parts.accountLibrary))
    , m_catalog(parts.catalog)
    , m_online(std::move(parts.online))
    , m_shareCode(std::move(parts.shareCode))
    , m_remoteSongs(std::move(parts.remoteSongs))
    , m_addonSearch(parts.addonSearch)
    , m_addonsInUse(std::move(parts.addonsInUse))
    , m_broadcasts(parts.broadcasts)
    , m_stationsApart(std::move(parts.stationsApart))
{
    m_typing.setSingleShot(true);
    m_typing.setInterval(TypingDelayMs);
    connect(&m_typing, &QTimer::timeout, this, &SearchViewModel::run);
    m_dwell.setSingleShot(true);
    m_dwell.setInterval(RecentDwellMs);
    connect(&m_dwell, &QTimer::timeout, this, [this] {
        // Only a query that stayed on screen joins the recent searches, so
        // the prefixes of one word typed along the way do not.
        if (m_state != QLatin1StringView("landing") && m_shownQuery == m_query.trimmed()) {
            record(m_shownQuery);
        }
    });
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, &SearchViewModel::followPlayer);
    connect(&m_actions, &core::TrackActions::likedChanged, this, [this](const QString& sourceKey, bool liked) {
        for (TrackListModel* list : {&m_topSongs, &m_songs, &m_videos, &m_stations}) {
            list->setLiked(sourceKey, liked);
        }
        if (m_topSong && core::catalogSourceKey(*m_topSong) == sourceKey && m_topSong->liked != liked) {
            m_topSong->liked = liked;
            emit resultsChanged();
        }
    });
    m_patience.setSingleShot(true);
    m_patience.setInterval(PatienceMs);
    connect(&m_patience, &QTimer::timeout, this, &SearchViewModel::endPatience);
    m_recent = core::RecentSearchStore::load(m_settings);
}

void SearchViewModel::setQuery(const QString& query)
{
    if (query == m_query) {
        return;
    }
    m_query = query;
    emit queryChanged();
    if (m_query.trimmed().size() < core::MinimumSearchQueryLength) {
        // Back to the landing at once; any answer still on its way is stale.
        m_typing.stop();
        m_dwell.stop();
        m_patience.stop();
        ++m_generation;
        if (m_addonSearch != nullptr) {
            m_addonSearch->cancel();
        }
        m_shownQuery.clear();
        m_heldAnswer.reset();
        if (m_state != QLatin1StringView("landing")) {
            // Browse stays alive between visits. Drop the old lists and their
            // artwork as soon as the query no longer has results to show.
            m_podcastsFound.clear();
            m_stationsFound.clear();
            showExtras({});
            showFound({});
            clearTop();
            clearPending();
            emit resultsChanged();
        }
        setState(QStringLiteral("landing"));
        return;
    }
    m_typing.start();
}

void SearchViewModel::searchNow()
{
    m_typing.stop();
    const QString query = m_query.trimmed();
    if (query.size() < core::MinimumSearchQueryLength) {
        return;
    }
    record(query);
    run();
}

void SearchViewModel::run()
{
    const QString query = m_query.trimmed();
    if (query.size() < core::MinimumSearchQueryLength) {
        return;
    }
    const quint64 generation = ++m_generation;
    m_patience.stop();
    m_heldAnswer.reset();
    if (m_addonSearch != nullptr) {
        m_addonSearch->cancel();
    }
    if (m_catalog != nullptr && m_online && m_online() && m_shareCode) {
        if (const std::optional<QString> code = m_shareCode(query)) {
            setState(QStringLiteral("landing"));
            m_navigator.push(Route(Route::Kind::Shared, {{QStringLiteral("code"), *code}}));
            return;
        }
    }
    startSearch(generation, query);
    // The last results stay on screen until this search answers.
    if (m_answeredGeneration != generation && m_state != QLatin1StringView("results")) {
        showWaiting();
    }
}

void SearchViewModel::startSearch(quint64 generation, const QString& query)
{
    searchStations(generation, query);
    m_podcastsFound.clear();
    if (m_catalog != nullptr && m_online && m_online()) {
        if (m_catalog->findsPodcastsApart()) {
            searchPodcasts(generation, query);
        }
        m_catalog->searchAll(query).then(this, [this, generation, query](const core::Result<core::catalog::SearchAll>& found) {
            if (generation != m_generation) {
                return;
            }
            m_answeredGeneration = generation;
            if (!found) {
                // "Search unavailable" with why and Retry, not "No results".
                m_shownQuery = query;
                m_errorText = core::net::userMessageOr(found.failure(), tr("Search is unavailable right now. Try again."));
                setState(QStringLiteral("error"));
                return;
            }
            applyOnline(generation, query, found.value());
        });
        return;
    }
    if (m_addonSearch != nullptr && m_addonsInUse && m_addonsInUse()) {
        searchAddons(generation, query);
        return;
    }
    QPointer<SearchViewModel> self(this);
    m_source.search(query, [self, generation, query](SearchHits hits) {
        if (!self) {
            return;
        }
        self->apply(generation, query, hits);
        if (self->m_remoteSongs && generation == self->m_generation) {
            self->joinRemote(generation, query, hits);
        }
    });
}

void SearchViewModel::searchStations(quint64 generation, const QString& query)
{
    m_stationsFound.clear();
    if (m_broadcasts == nullptr || !m_stationsApart || !m_stationsApart()) {
        return;
    }
    m_broadcasts->stationsNamed(query).then(
        this, [this, generation](const core::catalog::BroadcastSource::Stations& found) {
            if (generation != m_generation || !found || found.value().isEmpty()) {
                return;
            }
            m_stationsFound = found.value();
            if (isAnswered() && m_stations.count() == 0) {
                showStations(m_stationsFound);
                emit resultsChanged();
                setState(QStringLiteral("results"));
            }
        });
}

void SearchViewModel::searchPodcasts(quint64 generation, const QString& query)
{
    m_catalog->podcastsNamed(query).then(
        this, [this, generation](const core::catalog::BroadcastSource::Podcasts& found) {
            if (generation != m_generation || !found || found.value().isEmpty()) {
                return;
            }
            m_podcastsFound = found.value();
            if (isAnswered() && m_podcasts.count() == 0) {
                showPodcasts(m_podcastsFound);
                emit resultsChanged();
                setState(QStringLiteral("results"));
            }
        });
}

bool SearchViewModel::isAnswered() const
{
    return m_answeredGeneration == m_generation && m_state != QLatin1StringView("error");
}

void SearchViewModel::showPodcasts(const QList<core::catalog::CatalogItem>& podcasts)
{
    m_podcasts.setCards(cardsOf(podcasts, Shape::Square));
    m_onlinePodcasts = podcasts;
}

void SearchViewModel::showStations(const QList<core::Track>& stations)
{
    m_stations.setTracks(m_actions.withLikes(stations.mid(0, ExtrasShown)));
}

void SearchViewModel::showWaiting()
{
    showExtras({});
    showFound({});
    clearTop();
    m_topPending = true;
    m_songsPending = true;
    m_artistsState = QStringLiteral("loading");
    m_albumsState = QStringLiteral("loading");
    emit resultsChanged();
    setState(QStringLiteral("searching"));
}

void SearchViewModel::searchAddons(quint64 generation, const QString& query)
{
    if (m_state == QLatin1StringView("results")) {
        m_patience.start();
    }
    QPointer<SearchViewModel> self(this);
    m_source.search(query, [self, generation, query](const SearchHits& local) {
        if (!self || generation != self->m_generation) {
            return;
        }
        // A newer search cancels this one, so its results are always current.
        self->m_addonSearch->start(query, [self, query, local](const core::catalog::OnlineResults& results) {
            if (self) {
                self->takeAddonAnswer({.query = query, .local = local, .results = results});
            }
        });
    });
}

// The last search's results stay until this one has something to show in
// their place, so that the page changes once.
void SearchViewModel::takeAddonAnswer(const AddonAnswer& answer)
{
    if (m_patience.isActive() && isWaiting(answer.results) && !hasFindings(answer.results)) {
        m_heldAnswer = answer;
        return;
    }
    m_patience.stop();
    m_heldAnswer.reset();
    applyAddons(answer);
}

void SearchViewModel::endPatience()
{
    if (const std::optional<AddonAnswer> answer = std::exchange(m_heldAnswer, std::nullopt)) {
        applyAddons(*answer);
    } else {
        showWaiting();
    }
}

void SearchViewModel::applyAddons(const AddonAnswer& answer)
{
    using core::catalog::Progress;

    const core::catalog::OnlineResults& results = answer.results;
    m_answeredGeneration = m_generation;
    core::catalog::SearchAll shown = results.found;
    const std::function<bool(const core::Track&)> isLiked = m_actions.likedLookup();
    for (core::Track& song : shown.songs) {
        song.liked = isLiked(song);
    }
    // A song saved from an earlier search is in the library too.
    QSet<QString> inLibrary;
    for (const core::Track& song : answer.local.songs) {
        inLibrary.insert(core::catalogSourceKey(song));
    }
    shown.songs.removeIf([&inLibrary](const core::Track& song) { return inLibrary.contains(core::catalogSourceKey(song)); });
    shown.songs = answer.local.songs + shown.songs;
    if (!shown.topItem) {
        shown.topKind = shown.songs.isEmpty() ? QString() : QStringLiteral("song");
        shown.topSongIndex = shown.songs.isEmpty() ? -1 : 0;
    }

    // The library's own playlists come first, as its songs do.
    QList<CollectionCardModel::Card> ownPlaylists;
    for (const core::Track& playlist : answer.local.playlists) {
        ownPlaylists.append({.kind = QStringLiteral("playlist"),
                             .key = playlist.sourceUrl,
                             .title = playlist.title,
                             .subtitle = songCount(playlist.trackCount)});
    }
    noteShown(answer.query);
    showExtras(shown);
    showFound(shown, ownPlaylists);

    m_songsPending = results.songs == Progress::Waiting;
    m_artistsState = shown.artists.isEmpty() && results.artists == Progress::Waiting ? QStringLiteral("loading") : QString();
    m_albumsState.clear();
    if (shown.albums.isEmpty() && results.albums != Progress::Done) {
        m_albumsState = results.albums == Progress::Waiting ? QStringLiteral("loading") : QStringLiteral("failed");
    }
    // Shown once it is certain, and then it stays: later answers of the same
    // search never put another thing in its place.
    const bool isTopKnown = !results.found.topKind.isEmpty() || !isWaiting(results);
    if (m_topGeneration != m_generation) {
        clearTop();
        if (isTopKnown) {
            showTop(shown);
            m_topGeneration = m_generation;
        }
    }
    m_topPending = !isTopKnown;
    emit resultsChanged();
    showAddonState(results);
}

void SearchViewModel::showAddonState(const core::catalog::OnlineResults& results)
{
    using core::catalog::Progress;

    const QList<Progress> parts{results.songs, results.artists, results.albums};
    if (hasResults()) {
        setState(QStringLiteral("results"));
    } else if (parts.contains(Progress::Waiting)) {
        setState(QStringLiteral("searching"));
    } else if (parts.contains(Progress::Failed)) {
        m_errorText = tr("Search is unavailable right now. Try again.");
        setState(QStringLiteral("error"));
    } else {
        setState(QStringLiteral("empty"));
    }
}

bool SearchViewModel::hasResults() const
{
    return !m_hits.isEmpty() || m_artists.count() > 0 || m_albums.count() > 0 || m_playlists.count() > 0
        || m_uploads.count() > 0 || m_videos.count() > 0 || m_podcasts.count() > 0 || m_stations.count() > 0;
}

void SearchViewModel::showExtras(const core::catalog::SearchAll& found)
{
    m_videos.setTracks(m_actions.withLikes(found.videos.mid(0, ExtrasShown)));
    showStations(found.stations.isEmpty() ? m_stationsFound : found.stations);
    showPodcasts(found.podcasts.isEmpty() ? m_podcastsFound : found.podcasts);
    m_uploads.setItems(found.uploads.of(found.uploads.leadingType()).mid(0, UploadsShown));
}

void SearchViewModel::retryAlbums()
{
    if (m_addonSearch != nullptr) {
        m_addonSearch->retryAlbums();
    }
}

void SearchViewModel::joinRemote(quint64 generation, const QString& query, const SearchHits& local)
{
    m_remoteSongs(query).then(this, [this, generation, query, local](const core::Result<QList<core::Track>>& found) {
        if (generation != m_generation || !found || found.value().isEmpty()) {
            return;
        }
        SearchHits joined = local;
        QSet<QString> seen;
        for (const core::Track& song : local.songs) {
            seen.insert(core::catalogSourceKey(song));
        }
        for (const core::Track& song : found.value()) {
            const QString key = core::catalogSourceKey(song);
            if (!key.isEmpty() && !seen.contains(key)) {
                seen.insert(key);
                joined.songs.append(song);
            }
        }
        apply(generation, query, std::move(joined));
    });
}

void SearchViewModel::apply(quint64 generation, const QString& query, SearchHits hits)
{
    // A newer search has started since: this answer is stale.
    if (generation != m_generation) {
        return;
    }
    m_answeredGeneration = generation;
    m_shownQuery = query;
    m_dwell.start();
    showExtras({});

    QList<core::BrowseResultInput> inputs;
    for (const core::Track& song : hits.songs) {
        inputs.append({.kind = core::BrowseResultKind::Song,
                       .title = song.title,
                       .artist = song.artist,
                       .album = song.album,
                       .year = {},
                       .duration = song.durationText,
                       .key = core::catalogSourceKey(song),
                       .count = 0});
    }
    const qsizetype songInputs = inputs.size();
    for (const core::Track& playlist : hits.playlists) {
        inputs.append({.kind = core::BrowseResultKind::Playlist,
                       .title = playlist.title,
                       .artist = {},
                       .album = {},
                       .year = {},
                       .duration = {},
                       .key = playlist.sourceUrl,
                       .count = playlist.trackCount});
    }
    const core::GroupedBrowseResults grouped = core::buildGroupedBrowseResults(inputs, query, false);

    m_hits.clear();
    QList<CollectionCardModel::Card> artists;
    QList<CollectionCardModel::Card> albums;
    QList<CollectionCardModel::Card> playlists;
    auto coverOf = [&hits, songInputs](const core::BrowseResultEntity& entity) {
        for (const qsizetype index : entity.memberIndices) {
            if (index < songInputs) {
                const QUrl url = CoverSource::forLibraryTrack(hits.songs.at(index)).displayUrl();
                if (!url.isEmpty()) {
                    return url;
                }
            }
        }
        return QUrl();
    };
    for (const core::BrowseResultGroup& group : grouped.groups) {
        for (const core::BrowseResultEntity& entity : group.items) {
            switch (group.kind) {
            case core::BrowseResultKind::Song:
                if (entity.representativeIndex < songInputs) {
                    m_hits.append(hits.songs.at(entity.representativeIndex));
                }
                break;
            case core::BrowseResultKind::Album:
                albums.append({.kind = QStringLiteral("album"),
                               .key = entity.title,
                               .title = core::text::shownText(entity.title),
                               .subtitle = core::text::shownText(entity.subtitle),
                               .artworkUrl = coverOf(entity)});
                break;
            case core::BrowseResultKind::Artist:
                artists.append({.kind = QStringLiteral("artist"),
                                .key = entity.title,
                                .title = core::text::shownText(entity.title),
                                .subtitle = songCount(entity.memberIndices.size()),
                                .artworkUrl = coverOf(entity)});
                break;
            case core::BrowseResultKind::Playlist: {
                const qsizetype index = entity.representativeIndex - songInputs;
                if (index >= 0 && index < hits.playlists.size()) {
                    const core::Track& playlist = hits.playlists.at(index);
                    playlists.append({.kind = QStringLiteral("playlist"),
                                      .key = playlist.sourceUrl,
                                      .title = playlist.title,
                                      .subtitle = songCount(playlist.trackCount)});
                }
                break;
            }
            }
        }
    }

    // The top result: an artist or album named exactly as searched, else the
    // first song (the reference's comes from its server). An online search's
    // results go with it: they are not this search's.
    clearTop();
    m_onlineCards.clear();
    clearPending();
    auto takeTop = [this, &query](const QList<CollectionCardModel::Card>& cards, const QString& kind,
                                  const QString& label) {
        for (const CollectionCardModel::Card& card : cards) {
            if (card.title.compare(query, Qt::CaseInsensitive) == 0) {
                m_topKind = kind;
                m_topKey = card.key;
                m_topTitle = card.title;
                m_topPill = label;
                m_topDetail = kind == QLatin1StringView("album") ? card.subtitle : QString();
                m_topArtworkUrl = card.artworkUrl;
                m_topArtworkId = kind + QLatin1Char(':') + card.key;
                return true;
            }
        }
        return false;
    };
    if (!takeTop(artists, QStringLiteral("artist"), tr("Artist"))
        && !takeTop(albums, QStringLiteral("album"), tr("Album")) && !m_hits.isEmpty()) {
        const core::Track& song = m_hits.constFirst();
        showTopSong(song, CoverSource::forLibraryTrack(song));
    }

    m_artists.setCards(std::move(artists));
    m_albums.setCards(std::move(albums));
    m_playlists.setCards(std::move(playlists));
    m_topSongs.setTracks(m_hits.mid(0, TopSongCount));
    showSongs();
    followPlayer();
    emit resultsChanged();
    const bool any = !m_hits.isEmpty() || m_playlists.count() > 0 || m_stations.count() > 0;
    setState(any ? QStringLiteral("results") : QStringLiteral("empty"));
}

void SearchViewModel::applyOnline(quint64 generation, const QString& query, const core::catalog::SearchAll& found)
{
    if (generation != m_generation) {
        return;
    }
    m_answeredGeneration = generation;
    clearPending();
    noteShown(query);
    showExtras(found);
    showFound(found);
    clearTop();
    showTop(found);
    emit resultsChanged();
    setState(hasResults() ? QStringLiteral("results") : QStringLiteral("empty"));
}

void SearchViewModel::noteShown(const QString& query)
{
    // More results of the search on screen do not make it a new one.
    if (m_shownQuery != query || !m_dwell.isActive()) {
        m_dwell.start();
    }
    m_shownQuery = query;
}

void SearchViewModel::showFound(const core::catalog::SearchAll& found,
                                const QList<CollectionCardModel::Card>& ownPlaylists)
{
    m_hits = found.songs;
    m_onlineCards = {{QStringLiteral("artists"), found.artists},
                     {QStringLiteral("albums"), found.albums},
                     {QStringLiteral("playlists"), found.playlists}};
    m_artists.setCards(cardsOf(found.artists, Shape::Round));
    m_albums.setCards(cardsOf(found.albums, Shape::Square));
    m_playlists.setCards(ownPlaylists + cardsOf(found.playlists, Shape::Square));
    m_topSongs.setTracks(m_hits.mid(0, TopSongCount));
    showSongs();
    followPlayer();
}

void SearchViewModel::clearTop()
{
    m_topKind.clear();
    m_topTitle.clear();
    m_topPill.clear();
    m_topDetail.clear();
    m_topArtworkUrl.clear();
    m_topArtworkId.clear();
    m_topSong.reset();
    m_topKey.clear();
    m_onlineTop.reset();
}

void SearchViewModel::clearPending()
{
    m_topPending = false;
    m_songsPending = false;
    m_artistsState.clear();
    m_albumsState.clear();
}

// The service's own top result.
void SearchViewModel::showTop(const core::catalog::SearchAll& found)
{
    if (found.topKind == QLatin1StringView("song") && found.topSongIndex >= 0 && found.topSongIndex < found.songs.size()) {
        const core::Track& song = found.songs.at(found.topSongIndex);
        showTopSong(song, CoverSource::forTrack(song));
        return;
    }
    if (!found.topItem) {
        return;
    }
    const core::catalog::CatalogItem& item = *found.topItem;
    core::Track cover;
    cover.artworkUrl = item.artworkUrl;
    cover.sourceKind = QStringLiteral("remote");
    m_onlineTop = item;
    m_topKind = found.topKind;
    m_topKey = item.catalogId;
    m_topTitle = item.title;
    m_topArtworkUrl = CoverSource::forTrack(cover).displayUrl();
    m_topArtworkId = found.topKind + QLatin1Char(':') + item.title;
    // topDetail: "Artist"; a single or EP names its own kind first
    // ("Single · Artist"); otherwise "Album" or "Playlist", then who.
    if (found.topKind == QLatin1StringView("artist")) {
        m_topPill = tr("Artist");
    } else if (item.releaseKind != core::catalog::ReleaseKind::None && !item.subtitle.isEmpty()) {
        QStringList parts = item.subtitle.split(QStringLiteral(" · "));
        m_topPill = parts.takeFirst();
        m_topDetail = parts.join(QStringLiteral(" · "));
    } else {
        m_topPill = found.topKind == QLatin1StringView("album") ? tr("Album") : tr("Playlist");
        m_topDetail = item.subtitle;
    }
}

void SearchViewModel::showTopSong(const core::Track& song, const CoverSource& cover)
{
    m_topKind = QStringLiteral("song");
    m_topSong = song;
    m_topTitle = core::displayTitle(song.title);
    m_topPill = tr("Song");
    m_topDetail = core::text::shownText(song.artist);
    m_topArtworkUrl = cover.displayUrl();
    m_topArtworkId = CoverSource::placeholderIdFor(song);
}

QStringList SearchViewModel::songSorts() const
{
    return {tr("Relevance"), tr("Title"), tr("Artist"), tr("Duration")};
}

void SearchViewModel::setSongSort(int sort)
{
    if (sort < 0 || sort >= songSorts().size() || sort == m_songSort) {
        return;
    }
    m_songSort = sort;
    showSongs();
    emit resultsChanged();
}

void SearchViewModel::showSongs()
{
    QList<core::Track> songs = m_hits;
    if (m_songSort != 0) {
        QCollator collator;
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        const int sort = m_songSort;
        std::stable_sort(songs.begin(), songs.end(), [&collator, sort](const core::Track& a, const core::Track& b) {
            if (sort == 3) {
                return a.durationSeconds < b.durationSeconds;
            }
            return collator.compare(sort == 2 ? a.artist : a.title, sort == 2 ? b.artist : b.title) < 0;
        });
    }
    m_songs.setTracks(std::move(songs));
    followPlayer();
}

void SearchViewModel::setState(const QString& state)
{
    if (state != m_state) {
        m_state = state;
        emit stateChanged();
    }
}

void SearchViewModel::record(const QString& query)
{
    const QStringList next = core::RecentSearchStore::record(m_recent, query);
    if (next == m_recent) {
        return;
    }
    m_recent = next;
    core::RecentSearchStore::save(m_settings, m_recent);
    emit recentSearchesChanged();
}

void SearchViewModel::useRecent(int row)
{
    if (row < 0 || row >= m_recent.size()) {
        return;
    }
    setQuery(m_recent.at(row));
    searchNow();
}

void SearchViewModel::removeRecent(int row)
{
    if (row < 0 || row >= m_recent.size()) {
        return;
    }
    m_recent.removeAt(row);
    core::RecentSearchStore::save(m_settings, m_recent);
    emit recentSearchesChanged();
}

void SearchViewModel::clearRecents()
{
    if (m_recent.isEmpty()) {
        return;
    }
    m_recent.clear();
    core::RecentSearchStore::clear(m_settings);
    emit recentSearchesChanged();
}

void SearchViewModel::reloadForSource()
{
    refreshLanding();
    if (m_state == QLatin1StringView("landing")) {
        return;
    }
    m_typing.stop();
    run();
}

void SearchViewModel::refreshLanding()
{
    if (const std::optional<core::home::HomeLibrary> account = m_accountLibrary ? m_accountLibrary() : std::nullopt) {
        refreshAccountLanding(*account);
        return;
    }
    const QList<core::BrowseLandingCategory> categories =
        core::browseLandingCategories(m_groups.loadTopGenres(static_cast<int>(core::BrowseLandingCategoryLimit)));
    QList<CollectionCardModel::Card> tiles;
    // Shortcuts that would repeat a picture come last, when nothing else fills the rows.
    QList<CollectionCardModel::Card> repeats;
    QSet<QString> shownObjects;
    for (const core::BrowseLandingCategory& category : categories) {
        CollectionCardModel::Card tile = genreTile(category.isCurated ? kShortcutKind : kGenreKind, category.name);
        const bool isRepeat = category.isCurated && shownObjects.contains(tile.tileObject);
        shownObjects.insert(tile.tileObject);
        (isRepeat ? repeats : tiles).append(std::move(tile));
    }
    m_categories.setCards((tiles + repeats).mid(0, CategoryTileCount));
}

void SearchViewModel::refreshAccountLanding(const core::home::HomeLibrary& library)
{
    // views/search.ts renderBrowseLanding: the library's genres as the
    // reference ranks them (plays and likes count), else its artists, then
    // the default categories to fill two rows; every tile searches.
    static const QStringList defaults{QStringLiteral("Pop"),   QStringLiteral("Hip-Hop"), QStringLiteral("Electronic"),
                                      QStringLiteral("Chill"), QStringLiteral("Bollywood"), QStringLiteral("Rock"),
                                      QStringLiteral("Indie"), QStringLiteral("R&B"),       QStringLiteral("Jazz"),
                                      QStringLiteral("Lo-Fi")};
    const QList<core::Track> catalog = core::home::deriveHomeModel(library).catalog;
    const QStringList genres = core::home::rankedValues(catalog, true);
    const bool byGenre = !genres.isEmpty();
    const QStringList own = (byGenre ? genres : core::home::rankedValues(catalog, false)).mid(0, CategoryTileCount);
    QStringList others = defaults;
    others.removeIf([&own](const QString& genre) {
        return std::ranges::find(own, tileObjectOf(genre), &tileObjectOf) != own.cend();
    });

    QList<CollectionCardModel::Card> tiles;
    for (const QString& title : core::home::fillLabels(own, others, CategoryTileCount)) {
        tiles.append(genreTile(kShortcutKind, title));
    }
    m_categories.setCards(tiles);
}

void SearchViewModel::openCategory(int row)
{
    if (row < 0 || row >= m_categories.count()) {
        return;
    }
    const CollectionCardModel::Card tile = m_categories.cardAt(row);
    if (tile.kind == kGenreKind) {
        m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), QStringLiteral("genre")},
                                                         {QStringLiteral("key"), tile.key},
                                                         {QStringLiteral("title"), tile.title}}));
        return;
    }
    setQuery(tile.title);
    searchNow();
}

void SearchViewModel::openTop()
{
    if (m_topKind == QLatin1StringView("song") && m_topSong) {
        m_actions.play(*m_topSong, m_hits);
        return;
    }
    if (m_topKind.isEmpty()) {
        return;
    }
    if (m_onlineTop) {
        if (const std::optional<Route> route = catalog_routes::routeForItem(*m_onlineTop)) {
            m_navigator.push(*route);
        }
        return;
    }
    m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), m_topKind},
                                                     {QStringLiteral("key"), m_topKey},
                                                     {QStringLiteral("title"), m_topTitle}}));
}

CollectionCardModel* SearchViewModel::cardsNamed(const QString& group)
{
    return group == QLatin1StringView("artists") ? &m_artists
        : group == QLatin1StringView("albums")    ? &m_albums
        : group == QLatin1StringView("playlists") ? &m_playlists
        : group == QLatin1StringView("podcasts")  ? &m_podcasts
                                                  : nullptr;
}

const core::catalog::CatalogItem* SearchViewModel::onlineItem(const QString& group, int row)
{
    const CollectionCardModel* model = cardsNamed(group);
    if (model == nullptr || row < 0 || row >= model->count()) {
        return nullptr;
    }
    // The library's own cards come before the ones found online.
    const QList<core::catalog::CatalogItem>& items =
        group == QLatin1StringView("podcasts") ? m_onlinePodcasts : m_onlineCards[group];
    const qsizetype found = row - (model->count() - items.size());
    return found >= 0 && found < items.size() ? &items.at(found) : nullptr;
}

void SearchViewModel::openCard(const QString& group, int row)
{
    const CollectionCardModel* model = cardsNamed(group);
    if (model == nullptr || row < 0 || row >= model->count()) {
        return;
    }
    // Opening a result means the search found what was wanted.
    record(m_shownQuery);
    if (const core::catalog::CatalogItem* item = onlineItem(group, row)) {
        if (const std::optional<Route> route = catalog_routes::routeForItem(*item)) {
            m_navigator.push(*route);
        }
        return;
    }
    const CollectionCardModel::Card card = model->cardAt(row);
    m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), card.kind},
                                                     {QStringLiteral("key"), card.key},
                                                     {QStringLiteral("title"), card.title}}));
}

CatalogCardModel* SearchViewModel::onlineCard(const QString& group, int row)
{
    const core::catalog::CatalogItem* item = onlineItem(group, row);
    if (item == nullptr) {
        return nullptr;
    }
    m_menuCard.setItems({*item});
    return &m_menuCard;
}

CatalogCardModel* SearchViewModel::onlineTopCard()
{
    if (!m_onlineTop) {
        return nullptr;
    }
    m_menuCard.setItems({*m_onlineTop});
    return &m_menuCard;
}

bool SearchViewModel::prepareTopSongMenu()
{
    if (!m_topSong) {
        return false;
    }
    m_trackMenu.prepare(*m_topSong, m_hits);
    return true;
}

void SearchViewModel::openUpload(int row)
{
    const core::catalog::CatalogItem* item = m_uploads.itemAt(row);
    if (item == nullptr) {
        return;
    }
    record(m_shownQuery);
    if (item->track) {
        m_actions.play(*item->track);
        return;
    }
    if (const std::optional<Route> route = catalog_routes::routeForItem(*item)) {
        m_navigator.push(*route);
    }
}

void SearchViewModel::openAllUploads()
{
    if (const core::catalog::CatalogItem* first = m_uploads.itemAt(0)) {
        record(m_shownQuery);
        m_navigator.push(catalog_routes::routeForUploads(m_shownQuery, first->type));
    }
}

TrackListModel* SearchViewModel::listNamed(const QString& list)
{
    if (list == QLatin1StringView("top")) {
        return &m_topSongs;
    }
    if (list == QLatin1StringView("videos")) {
        return &m_videos;
    }
    if (list == QLatin1StringView("stations")) {
        return &m_stations;
    }
    return list == QLatin1StringView("all") ? &m_songs : nullptr;
}

void SearchViewModel::playSong(const QString& list, int row)
{
    TrackListModel* model = listNamed(list);
    if (model == nullptr || row < 0 || row >= model->count()) {
        return;
    }
    record(m_shownQuery);
    // Just the clicked song: results are not a playlist, so autoplay fills
    // Up Next after it (the reference's play: "single").
    m_actions.play(model->trackAt(row));
}

void SearchViewModel::likeTop()
{
    if (m_topSong) {
        [[maybe_unused]] const std::optional<bool> liked = m_actions.toggleLike(*m_topSong);
    }
}

void SearchViewModel::likeSong(const QString& list, int row)
{
    TrackListModel* model = listNamed(list);
    if (model != nullptr && row >= 0 && row < model->count()) {
        [[maybe_unused]] const std::optional<bool> liked = m_actions.toggleLike(model->trackAt(row));
    }
}

void SearchViewModel::prepareSongMenu(const QString& list, int row)
{
    TrackListModel* model = listNamed(list);
    if (model != nullptr && row >= 0 && row < model->count()) {
        m_trackMenu.prepare(model->trackAt(row), model->tracks());
    }
}

void SearchViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_player.currentTrack();
    const QString key = current ? core::catalogSourceKey(*current) : QString();
    for (TrackListModel* list : {&m_topSongs, &m_songs, &m_videos, &m_stations}) {
        list->setPlayingKey(key);
    }
}

} // namespace lmp::ui
