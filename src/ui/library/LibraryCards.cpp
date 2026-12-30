#include "ui/library/LibraryCards.h"

#include <QCoreApplication>
#include <QUrl>

#include <utility>

#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"
#include "core/library/HomeMixService.h"
#include "core/library/TrackActions.h"
#include "core/text/StoredTexts.h"
#include "ui/home/MixNames.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/library/SystemPlaylists.h"
#include "ui/player/CoverSource.h"

namespace lmp::ui {

namespace {

using core::text::shownText;

constexpr int kDaysOfAWeek = 7;
constexpr int kDaysOfAMonth = 30;
constexpr QLatin1StringView kLikedSongs{"smart-liked"};

QString countLabel(int count)
{
    return QCoreApplication::translate("LibraryCards", "%n song(s)", nullptr, count);
}

// A card's cover by the same rules as a song's (CoverSource), so remote
// pictures and account cover links load the way the mode needs.
QUrl coverFor(const QString& artworkUrl)
{
    if (artworkUrl.isEmpty()) {
        return {};
    }
    core::Track cover;
    cover.artworkUrl = artworkUrl;
    cover.sourceKind = QStringLiteral("remote");
    return CoverSource::forTrack(cover).displayUrl();
}

} // namespace

AddedWhen addedWhen(double addedAt, const QDateTime& now)
{
    if (addedAt <= 0) {
        return AddedWhen::Earlier;
    }
    const QDate day = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(addedAt)).date();
    const qint64 daysAgo = day.daysTo(now.toLocalTime().date());
    if (daysAgo <= 0) {
        return AddedWhen::Today;
    }
    if (daysAgo < kDaysOfAWeek) {
        return AddedWhen::ThisWeek;
    }
    return daysAgo < kDaysOfAMonth ? AddedWhen::ThisMonth : AddedWhen::Earlier;
}

QList<LibraryCard> libraryAlbums(core::db::GroupQueries& groups)
{
    QList<LibraryCard> albums;
    for (const core::Track& album : groups.loadAlbums()) {
        // An album the user made opens as one ("album-collection"), with its own order.
        CollectionCardModel::Card card{
            .kind = album.sourceKind.isEmpty() ? QStringLiteral("album") : album.sourceKind,
            .key = album.sourceUrl.isEmpty() ? album.title : album.sourceUrl,
            .title = shownText(album.title),
            .subtitle = album.artist.isEmpty() ? countLabel(album.trackCount) : shownText(album.artist),
            .artworkUrl = coverFor(album.artworkUrl)};
        albums.append({.card = std::move(card), .addedAt = album.dateAddedSortKey, .songCount = album.trackCount});
    }
    return albums;
}

QList<LibraryCard> libraryArtists(core::db::GroupQueries& groups)
{
    QList<LibraryCard> artists;
    for (const core::Track& artist : groups.loadArtists()) {
        CollectionCardModel::Card card{.kind = QStringLiteral("artist"),
                                       .key = artist.sourceUrl.isEmpty() ? artist.title : artist.sourceUrl,
                                       .title = shownText(artist.title),
                                       .subtitle = artist.artist,
                                       .artworkUrl = coverFor(artist.artworkUrl),
                                       // By name, as the artist's page and the catalogue have it.
                                       .artworkId = QStringLiteral("artist:") + artist.title};
        artists.append({.card = std::move(card), .addedAt = artist.dateAddedSortKey, .songCount = artist.trackCount});
    }
    return artists;
}

QList<CollectionCardModel::Card> libraryPlaylists(core::db::LibraryQueries& library, core::TrackActions& actions)
{
    QList<CollectionCardModel::Card> cards;
    for (const SystemPlaylist& system : systemPlaylists()) {
        core::db::TrackQuery probe = system.query;
        probe.limit = 1;
        const int count = library.loadTrackPage(probe).totalCount;
        // Most Played and Recently Added fill themselves, so an empty one is
        // only a dead card; Liked Songs stays, since its page says how to fill it.
        if (count == 0 && system.key != kLikedSongs) {
            continue;
        }
        cards.append({.kind = QStringLiteral("system"),
                      .key = system.key,
                      .title = system.title,
                      .subtitle = countLabel(count),
                      .artworkUrl = QUrl(PlaceholderArtImageProvider::playlistSource(system.cover))});
    }
    for (const core::Track& playlist : actions.playlists()) {
        cards.append({.kind = QStringLiteral("playlist"),
                      .key = playlist.sourceUrl,
                      .title = playlist.title,
                      .subtitle = countLabel(playlist.trackCount),
                      .artworkUrl = coverFor(playlist.artworkUrl)});
    }
    return cards;
}

QList<CollectionCardModel::Card> libraryMixes(const core::HomeMixService& mixes)
{
    QList<CollectionCardModel::Card> cards;
    for (const core::HomeMix& mix : mixes.mixes()) {
        if (mix.tracks.isEmpty()) {
            continue;
        }
        const MixNames names = namesOf(mix);
        cards.append({.kind = QStringLiteral("mix"),
                      .key = mix.id,
                      .title = names.title,
                      .subtitle = mix.description,
                      .label = names.label,
                      .silk = SilkLook::forCover(mix.cover)});
    }
    return cards;
}

} // namespace lmp::ui
