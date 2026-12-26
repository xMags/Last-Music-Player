#include "core/addon/AddonAnswers.h"

#include "core/addon/AddonItemIdentity.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QRegularExpression>

#include <algorithm>
#include <utility>

namespace lmp::core::addon {

namespace {

constexpr qsizetype kMaxFound = 60;
constexpr qsizetype kMaxSuggestions = 10;
constexpr qsizetype kMaxOnPage = 100;
// The most an import may bring.
constexpr qsizetype kMaxListSongs = 5000;
constexpr qsizetype kMaxEpisodes = 1000;
constexpr qsizetype kMaxStations = 200;
constexpr qsizetype kMaxTiles = 100;
constexpr qsizetype kMaxMoodRows = 20;
constexpr qsizetype kMaxLyricsLength = 20000;
constexpr qsizetype kMaxSkips = 100;

struct ShelfTexts {
    Q_DECLARE_TR_FUNCTIONS(Catalog)
};

[[nodiscard]] QJsonObject rootOf(const QByteArray& body)
{
    return QJsonDocument::fromJson(body).object();
}

struct TopResult {
    QString kind;
    int songIndex = -1;
    std::optional<catalog::CatalogItem> item;
};

// `top` names the list whose first entry is the best match.
[[nodiscard]] TopResult topOf(const QString& top, const catalog::SearchAll& found)
{
    if (top == QLatin1StringView("songs") && !found.songs.isEmpty()) {
        return {QStringLiteral("song"), 0, std::nullopt};
    }
    if (top == QLatin1StringView("artists") && !found.artists.isEmpty()) {
        return {QStringLiteral("artist"), -1, found.artists.first()};
    }
    if (top == QLatin1StringView("albums") && !found.albums.isEmpty()) {
        return {QStringLiteral("album"), -1, found.albums.first()};
    }
    if (top == QLatin1StringView("playlists") && !found.playlists.isEmpty()) {
        return {QStringLiteral("playlist"), -1, found.playlists.first()};
    }
    return {};
}

void addShelf(QList<catalog::Shelf>& shelves, const QString& id, const QString& title, catalog::ResourceType type,
              QList<catalog::CatalogItem> items)
{
    if (items.isEmpty()) {
        return;
    }
    catalog::Shelf shelf;
    shelf.id = id;
    shelf.title = title;
    shelf.type = type;
    shelf.items = std::move(items);
    shelves.append(std::move(shelf));
}

[[nodiscard]] QList<AddonMood> tilesOf(const QJsonValue& entries)
{
    static const QRegularExpression colorPattern(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    QList<AddonMood> tiles;
    for (const QJsonValue& value : entries.toArray()) {
        const QJsonObject object = value.toObject();
        const QString color = object.value(QLatin1StringView("color")).toString();
        const AddonMood tile{idOf(object), textOf(object.value(QLatin1StringView("title")), MaxTitleLength),
                             colorPattern.match(color).hasMatch() ? color : QString()};
        if (!tile.id.isEmpty() && !tile.title.isEmpty() && tiles.size() < kMaxTiles) {
            tiles.append(tile);
        }
    }
    return tiles;
}

[[nodiscard]] std::optional<catalog::Detail> listPage(const std::optional<catalog::CatalogItem>& item,
                                                      QList<Track> tracks)
{
    if (!item) {
        return std::nullopt;
    }
    catalog::Detail page;
    page.item = *item;
    page.tracks = std::move(tracks);
    return page;
}

} // namespace

bool AddonFindings::isEmpty() const
{
    return found.songs.isEmpty() && found.artists.isEmpty() && found.albums.isEmpty() && found.playlists.isEmpty()
        && videos.isEmpty() && podcasts.isEmpty();
}

std::optional<AddonFindings> parseSearch(const QByteArray& body, const AddonHost& host)
{
    const QJsonObject root = rootOf(body);
    if (!root.value(QLatin1StringView("songs")).isArray()) {
        return std::nullopt;
    }
    AddonFindings findings;
    findings.found.songs = songsOf(root.value(QLatin1StringView("songs")), host, kMaxFound);
    findings.found.artists = artistsOf(root.value(QLatin1StringView("artists")), host, kMaxFound);
    findings.found.albums = albumsOf(root.value(QLatin1StringView("albums")), host, kMaxFound);
    findings.found.playlists = playlistsOf(root.value(QLatin1StringView("playlists")), host, kMaxFound);
    findings.videos = songsOf(root.value(QLatin1StringView("videos")), host, kMaxFound);
    findings.podcasts = podcastsOf(root.value(QLatin1StringView("podcasts")), host, kMaxFound);

    TopResult top = topOf(root.value(QLatin1StringView("top")).toString(), findings.found);
    findings.found.topKind = top.kind;
    findings.found.topSongIndex = top.songIndex;
    findings.found.topItem = std::move(top.item);
    return findings;
}

std::optional<QStringList> parseSuggestions(const QByteArray& body)
{
    const QJsonValue entries = rootOf(body).value(QLatin1StringView("suggestions"));
    if (!entries.isArray()) {
        return std::nullopt;
    }
    QStringList suggestions;
    for (const QJsonValue& entry : entries.toArray()) {
        const QString suggestion = textOf(entry, MaxTextLength);
        if (!suggestion.isEmpty() && !suggestions.contains(suggestion) && suggestions.size() < kMaxSuggestions) {
            suggestions.append(suggestion);
        }
    }
    return suggestions;
}

std::optional<catalog::Detail> parseArtistPage(const QByteArray& body, const AddonHost& host)
{
    using catalog::ArtistSection;
    using catalog::ResourceType;

    const QJsonObject root = rootOf(body);
    std::optional<catalog::Detail> page =
        listPage(artistOf(root, host), songsOf(root.value(QLatin1StringView("songs")), host, kMaxOnPage));
    if (!page) {
        return std::nullopt;
    }
    QList<catalog::Shelf>& sections = page->sections;
    addShelf(sections, catalog::artistSectionId(ArtistSection::TopSongs), ShelfTexts::tr("Top Songs"),
             ResourceType::Song, songCards(page->tracks));
    addShelf(sections, catalog::artistSectionId(ArtistSection::Albums), ShelfTexts::tr("Albums"), ResourceType::Album,
             albumsOf(root.value(QLatin1StringView("albums")), host, kMaxOnPage));
    addShelf(sections, catalog::artistSectionId(ArtistSection::Singles), ShelfTexts::tr("Singles & EPs"),
             ResourceType::Album, albumsOf(root.value(QLatin1StringView("singles")), host, kMaxOnPage));
    addShelf(sections, QStringLiteral("videos"), ShelfTexts::tr("Videos"), ResourceType::Song,
             songCards(songsOf(root.value(QLatin1StringView("videos")), host, kMaxOnPage)));
    addShelf(sections, QStringLiteral("playlists"), ShelfTexts::tr("Playlists"), ResourceType::Playlist,
             playlistsOf(root.value(QLatin1StringView("playlists")), host, kMaxOnPage));
    addShelf(sections, catalog::artistSectionId(ArtistSection::SimilarArtists), ShelfTexts::tr("Similar Artists"),
             ResourceType::Artist, artistsOf(root.value(QLatin1StringView("similarArtists")), host, kMaxOnPage));
    return page;
}

std::optional<catalog::Detail> parseAlbumPage(const QByteArray& body, const AddonHost& host)
{
    const QJsonObject root = rootOf(body);
    return listPage(albumOf(root, host), songsOf(root.value(QLatin1StringView("songs")), host, kMaxListSongs));
}

std::optional<catalog::Detail> parsePlaylistPage(const QByteArray& body, const AddonHost& host)
{
    const QJsonObject root = rootOf(body);
    return listPage(playlistOf(root, host), songsOf(root.value(QLatin1StringView("songs")), host, kMaxListSongs));
}

std::optional<catalog::Detail> parsePodcastPage(const QByteArray& body, const AddonHost& host)
{
    const QJsonObject root = rootOf(body);
    return listPage(podcastOf(root, host), episodesOf(root.value(QLatin1StringView("episodes")), host, kMaxEpisodes));
}

std::optional<QList<Track>> parseSongList(const QByteArray& body, const AddonHost& host)
{
    const QJsonValue songs = rootOf(body).value(QLatin1StringView("songs"));
    return songs.isArray() ? std::optional(songsOf(songs, host, kMaxOnPage)) : std::nullopt;
}

std::optional<QList<Track>> parseStations(const QByteArray& body, const AddonHost& host)
{
    const QJsonValue stations = rootOf(body).value(QLatin1StringView("stations"));
    return stations.isArray() ? std::optional(stationsOf(stations, host, kMaxStations)) : std::nullopt;
}

std::optional<QList<catalog::CatalogItem>> parsePodcasts(const QByteArray& body, const AddonHost& host)
{
    const QJsonValue podcasts = rootOf(body).value(QLatin1StringView("podcasts"));
    return podcasts.isArray() ? std::optional(podcastsOf(podcasts, host, kMaxOnPage)) : std::nullopt;
}

std::optional<AddonMoods> parseMoods(const QByteArray& body)
{
    const QJsonObject root = rootOf(body);
    const AddonMoods moods{tilesOf(root.value(QLatin1StringView("moods"))),
                           tilesOf(root.value(QLatin1StringView("genres"))),
                           tilesOf(root.value(QLatin1StringView("decades")))};
    const bool isAnswer = root.contains(QLatin1StringView("moods")) || root.contains(QLatin1StringView("genres"))
        || root.contains(QLatin1StringView("decades"));
    return isAnswer ? std::optional(moods) : std::nullopt;
}

std::optional<AddonMoodPage> parseMoodPage(const QByteArray& body, const AddonHost& host)
{
    const QJsonObject root = rootOf(body);
    if (!root.value(QLatin1StringView("rows")).isArray()) {
        return std::nullopt;
    }
    AddonMoodPage page;
    page.title = textOf(root.value(QLatin1StringView("title")), MaxTitleLength);
    for (const QJsonValue& value : root.value(QLatin1StringView("rows")).toArray()) {
        if (page.rows.size() == kMaxMoodRows) {
            break;
        }
        const QJsonObject row = value.toObject();
        const QString id = QStringLiteral("playlists-") + QString::number(page.rows.size());
        addShelf(page.rows, id, textOf(row.value(QLatin1StringView("title")), MaxTitleLength),
                 catalog::ResourceType::Playlist,
                 playlistsOf(row.value(QLatin1StringView("playlists")), host, kMaxOnPage));
    }
    return page;
}

std::optional<AddonLyrics> parseLyricsText(const QByteArray& body)
{
    const QJsonObject root = rootOf(body);
    const AddonLyrics lyrics{paragraphsOf(root.value(QLatin1StringView("text")), kMaxLyricsLength),
                             textOf(root.value(QLatin1StringView("source")), MaxTextLength)};
    return lyrics.text.isEmpty() ? std::nullopt : std::optional(lyrics);
}

std::optional<QList<AddonSkip>> parseSkips(const QByteArray& body)
{
    const QJsonValue entries = rootOf(body).value(QLatin1StringView("skips"));
    if (!entries.isArray()) {
        return std::nullopt;
    }
    QList<AddonSkip> skips;
    for (const QJsonValue& value : entries.toArray()) {
        const QJsonObject object = value.toObject();
        const AddonSkip skip{object.value(QLatin1StringView("startMs")).toInteger(-1),
                             object.value(QLatin1StringView("endMs")).toInteger(-1)};
        if (skip.startMs >= 0 && skip.endMs > skip.startMs && skips.size() < kMaxSkips) {
            skips.append(skip);
        }
    }
    std::ranges::sort(skips, {}, &AddonSkip::startMs);

    QList<AddonSkip> joined;
    for (const AddonSkip& skip : std::as_const(skips)) {
        if (!joined.isEmpty() && skip.startMs <= joined.last().endMs) {
            joined.last().endMs = std::max(joined.last().endMs, skip.endMs);
        } else {
            joined.append(skip);
        }
    }
    return joined;
}

} // namespace lmp::core::addon
