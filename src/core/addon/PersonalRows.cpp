#include "core/addon/PersonalRows.h"

#include "core/addon/AddonItems.h"
#include "core/addon/AddonList.h"
#include "core/addon/AddonPages.h"
#include "core/library/SameSong.h"
#include "core/library/ShortSongName.h"
#include "core/model/CatalogSourceKey.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <utility>

namespace lmp::core::addon {

namespace {

constexpr QLatin1StringView kSimilarSongs{"personal:similar-songs"};
constexpr QLatin1StringView kReleases{"personal:releases"};
constexpr QLatin1StringView kDiscoveryMix{"personal:discovery"};
constexpr QLatin1StringView kArtistMix{"personal:artist:"};

// Early in the year last year's releases still count as new.
constexpr int kNewForMonths = 3;

constexpr QLatin1StringView kDiscoveryCover{"discovery-mix"};
constexpr std::array<QLatin1StringView, 4> kArtistCovers{QLatin1StringView("braid"), QLatin1StringView("knot"),
                                                         QLatin1StringView("rings"), QLatin1StringView("twist")};

[[nodiscard]] QString mixText(const char* text)
{
    return QCoreApplication::translate("Mixes", text);
}

[[nodiscard]] AddonHomeRow rowOf(const catalog::Shelf& shelf)
{
    return {shelf.id, shelf.title, {}, shelf};
}

// The addon may only have been away for a moment.
[[nodiscard]] bool mayWorkLater(const Failure& failure)
{
    switch (failure.kind) {
    case FailureKind::Network:
    case FailureKind::Timeout:
    case FailureKind::Server:
    case FailureKind::RateLimited:
        return true;
    default:
        return false;
    }
}

// The rows before their entries are found.
[[nodiscard]] catalog::Shelf emptySongsLike(const Track& song)
{
    catalog::Shelf shelf;
    shelf.id = kSimilarSongs;
    shelf.title = QCoreApplication::translate("PersonalRows", "More like %1")
                      .arg(shortSongName(song.title, song.artist));
    shelf.type = catalog::ResourceType::Song;
    return shelf;
}

[[nodiscard]] catalog::Shelf emptyReleases()
{
    catalog::Shelf shelf;
    shelf.id = kReleases;
    shelf.title = QCoreApplication::translate("PersonalRows", "New from artists you love");
    shelf.type = catalog::ResourceType::Album;
    return shelf;
}

// An artist's albums and singles from `year` on.
[[nodiscard]] QList<catalog::CatalogItem> releasesSince(int year, const catalog::Detail& artist)
{
    const QString albums = catalog::artistSectionId(catalog::ArtistSection::Albums);
    const QString singles = catalog::artistSectionId(catalog::ArtistSection::Singles);
    QList<catalog::CatalogItem> releases;
    for (const catalog::Shelf& section : artist.sections) {
        if (section.id != albums && section.id != singles) {
            continue;
        }
        for (const catalog::CatalogItem& release : section.items) {
            if (release.releaseDate.left(4).toInt() >= year) {
                releases.append(release);
            }
        }
    }
    return releases;
}

// The list in turns: the first of each, then the second of each.
[[nodiscard]] QList<Track> interleaved(const QList<QList<Track>>& lists)
{
    qsizetype longest = 0;
    for (const QList<Track>& list : lists) {
        longest = std::max(longest, list.size());
    }
    QList<Track> songs;
    for (qsizetype place = 0; place < longest; ++place) {
        for (const QList<Track>& list : lists) {
            if (place < list.size()) {
                songs.append(list.at(place));
            }
        }
    }
    return songs;
}

} // namespace

PersonalRows::PersonalRows(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
}

void PersonalRows::load(const ListenerTaste& taste)
{
    planTheDay(taste);
    planSimilarSongs(taste.lastPlayed);
    planFailedAgain();
    askNext();
}

void PersonalRows::clear()
{
    ++m_request;
    m_asked.reset();
    m_steps.clear();
    m_failed.clear();
    m_similarTo.clear();
    m_dayKey.clear();
    m_discoveries.clear();
    const bool hadRows = !rows().isEmpty();
    const bool hadMixes = !mixes().isEmpty();
    m_similarSongs = {};
    m_releases = {};
    m_artistMixes.clear();
    m_discoveryMix.reset();
    if (hadRows) {
        emit changed();
    }
    if (hadMixes) {
        emit mixesChanged();
    }
}

QList<AddonHomeRow> PersonalRows::rows() const
{
    QList<AddonHomeRow> rows;
    for (const catalog::Shelf& shelf : {m_similarSongs, m_releases}) {
        if (!shelf.items.isEmpty()) {
            rows.append(rowOf(shelf));
        }
    }
    return rows;
}

QList<AddonHomeRow> PersonalRows::rowsAndPlaces() const
{
    QList<AddonHomeRow> rows;
    const auto add = [&rows](const catalog::Shelf& found, const std::optional<catalog::Shelf>& place) {
        if (!found.items.isEmpty()) {
            rows.append(rowOf(found));
        } else if (place) {
            rows.append(rowOf(*place));
            rows.last().isToCome = true;
        }
    };
    const std::optional<Track> song = songAskedAbout();
    add(m_similarSongs, song ? std::optional(emptySongsLike(*song)) : std::nullopt);
    add(m_releases, isToCome(Step::Kind::Releases) ? std::optional(emptyReleases()) : std::nullopt);
    return rows;
}

std::optional<AddonHomeRow> PersonalRows::row(const QString& key) const
{
    for (const AddonHomeRow& row : rows()) {
        if (row.key == key) {
            return row;
        }
    }
    return std::nullopt;
}

QList<HomeMix> PersonalRows::mixes() const
{
    QList<HomeMix> mixes;
    if (m_discoveryMix) {
        mixes.append(*m_discoveryMix);
    }
    return mixes + m_artistMixes;
}

void PersonalRows::planSimilarSongs(const std::optional<Track>& lastPlayed)
{
    const bool canAsk = m_deps.addons.abilities().testFlag(AddonAbility::Radio);
    const QString key = lastPlayed && canAsk ? catalogSourceKey(*lastPlayed) : QString();
    if (key.isEmpty() || key == m_similarTo) {
        return;
    }
    m_similarTo = key;
    const auto isAboutSong = [](const Step& step) { return step.kind == Step::Kind::SimilarSongs; };
    m_steps.removeIf(isAboutSong);
    m_failed.removeIf(isAboutSong);
    m_steps.prepend({.kind = Step::Kind::SimilarSongs, .song = *lastPlayed, .artist = {}});
}

void PersonalRows::planTheDay(const ListenerTaste& taste)
{
    const AddonAbilities abilities = m_deps.addons.abilities();
    const QDate today = m_deps.today();
    // Likes and plays during the day change nothing, except the first ones.
    const QString key = QStringLiteral("%1|%2|%3|%4")
                            .arg(today.toString(Qt::ISODate))
                            .arg(abilities.toInt())
                            .arg(taste.artists.isEmpty())
                            .arg(taste.songs.isEmpty());
    if (key == m_dayKey) {
        return;
    }
    clear();
    m_dayKey = key;

    if (abilities.testFlag(AddonAbility::Radio)) {
        for (const QString& artist : taste.artists.mid(0, MixedArtists)) {
            m_steps.append({.kind = Step::Kind::ArtistMix, .song = {}, .artist = artist});
        }
        // Another part of the songs every day.
        const qsizetype seeds = std::min(DiscoverySeeds, taste.songs.size());
        for (qsizetype seed = 0; seed < seeds; ++seed) {
            const qsizetype place = (today.toJulianDay() * DiscoverySeeds + seed) % taste.songs.size();
            m_steps.append({.kind = Step::Kind::Discovery, .song = taste.songs.at(place), .artist = {}});
        }
    }
    if (abilities.testFlag(AddonAbility::Pages)) {
        for (const QString& artist : taste.artists) {
            m_steps.append({.kind = Step::Kind::Releases, .song = {}, .artist = artist});
        }
    }
}

void PersonalRows::planFailedAgain()
{
    for (const Step& step : std::exchange(m_failed, {})) {
        // The question about the last song always goes first.
        const bool goesFirst = step.kind == Step::Kind::SimilarSongs;
        m_steps.insert(goesFirst ? 0 : m_steps.size(), step);
    }
}

void PersonalRows::askNext()
{
    if (m_asked || m_steps.isEmpty()) {
        return;
    }
    const Step next = m_steps.takeFirst();
    m_asked = next;
    ask(next);
}

void PersonalRows::ask(const Step& step)
{
    const auto isCurrent = [this, request = m_request]() { return request == m_request; };
    if (step.kind == Step::Kind::Releases) {
        m_deps.pages.artistNamed(step.artist).then(this, [this, step, isCurrent](const Result<catalog::Detail>& page) {
            if (isCurrent()) {
                m_asked.reset();
                if (!page && mayWorkLater(page.failure())) {
                    m_failed.append(step);
                }
                takeArtistPage(page);
                askNext();
            }
        });
        return;
    }
    QFuture<AddonRadio::Songs> songs =
        step.kind == Step::Kind::ArtistMix ? m_deps.radio.likeArtist(step.artist) : m_deps.radio.like(step.song);
    songs.then(this, [this, step, isCurrent](const AddonRadio::Songs& found) {
        if (isCurrent()) {
            m_asked.reset();
            if (!found && mayWorkLater(found.failure())) {
                m_failed.append(step);
            }
            takeSongs(step, found);
            askNext();
        }
    });
}

void PersonalRows::takeSongs(const Step& step, const AddonRadio::Songs& songs)
{
    const QList<Track> found = songs.valueOr({});
    switch (step.kind) {
    case Step::Kind::SimilarSongs:
        if (songs) {
            showSimilarSongs(step.song, found);
        } else {
            emit changed();
        }
        break;
    case Step::Kind::ArtistMix:
        addArtistMix(step.artist, found);
        break;
    case Step::Kind::Discovery:
        m_discoveries.append(found);
        if (!isPlanned(Step::Kind::Discovery)) {
            mixDiscoveries();
        }
        break;
    case Step::Kind::Releases:
        break;
    }
}

void PersonalRows::takeArtistPage(const Result<catalog::Detail>& page)
{
    if (page) {
        const int firstNewYear = m_deps.today().addMonths(-kNewForMonths).year();
        QList<catalog::CatalogItem> releases = std::exchange(m_releases.items, {});
        releases.append(releasesSince(firstNewYear, page.value()).mid(0, MostReleasesPerArtist));
        m_releases = emptyReleases();
        m_releases.items = std::move(releases);
    }
    // Also with nothing new: the row's place goes with the last question.
    emit changed();
}

void PersonalRows::showSimilarSongs(const Track& song, const QList<Track>& songs)
{
    m_similarSongs = {};
    if (!songs.isEmpty()) {
        m_similarSongs = emptySongsLike(song);
        m_similarSongs.items = songCards(songs);
    }
    emit changed();
}

void PersonalRows::addArtistMix(const QString& artist, const QList<Track>& songs)
{
    if (songs.isEmpty()) {
        return;
    }
    HomeMix mix;
    mix.id = kArtistMix + comparableText(artist);
    mix.title = mixText(QT_TRANSLATE_NOOP("Mixes", "%1 Mix")).arg(artist);
    mix.cover = kArtistCovers.at(static_cast<std::size_t>(m_artistMixes.size()) % kArtistCovers.size());
    mix.description = mixText(QT_TRANSLATE_NOOP("Mixes", "Songs by %1 and similar artists.")).arg(artist);
    mix.tracks = songs.mid(0, MixLength);
    m_artistMixes.append(std::move(mix));
    emit mixesChanged();
}

void PersonalRows::mixDiscoveries()
{
    QSet<QString> known;
    for (const Track& song : m_deps.library()) {
        known.insert(songNameKey(song.title, song.artist));
    }
    QList<Track> songs;
    for (const Track& song : interleaved(m_discoveries)) {
        const QString name = songNameKey(song.title, song.artist);
        if (songs.size() < DiscoveryLength && !known.contains(name)) {
            known.insert(name);
            songs.append(song);
        }
    }
    m_discoveryMix.reset();
    if (!songs.isEmpty()) {
        HomeMix mix;
        mix.id = kDiscoveryMix;
        mix.title = mixText(QT_TRANSLATE_NOOP("Mixes", "Discovery Mix"));
        mix.cover = kDiscoveryCover;
        mix.description = mixText(QT_TRANSLATE_NOOP("Mixes", "Songs you don't have yet, different every day."));
        mix.tracks = std::move(songs);
        m_discoveryMix = std::move(mix);
    }
    emit mixesChanged();
}

bool PersonalRows::isPlanned(Step::Kind kind) const
{
    return std::ranges::any_of(m_steps, [kind](const Step& step) { return step.kind == kind; });
}

bool PersonalRows::isToCome(Step::Kind kind) const
{
    return (m_asked && m_asked->kind == kind) || isPlanned(kind);
}

std::optional<Track> PersonalRows::songAskedAbout() const
{
    // The question about it is always planned as the first.
    if (!m_steps.isEmpty() && m_steps.first().kind == Step::Kind::SimilarSongs) {
        return m_steps.first().song;
    }
    return m_asked && m_asked->kind == Step::Kind::SimilarSongs ? std::optional(m_asked->song) : std::nullopt;
}

} // namespace lmp::core::addon
