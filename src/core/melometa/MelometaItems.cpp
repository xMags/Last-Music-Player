#include "core/melometa/MelometaItems.h"

#include "core/catalog/CatalogParser.h"
#include "core/library/LibraryScanner.h"
#include "core/melometa/MelometaIds.h"

#include <utility>

namespace lmp::core::melometa {

bool isMelometa(const account::LibraryArtistIdentity& identity)
{
    return identity.provider == MelometaTag;
}

Track trackOf(const ListedSong& song, qint64 durationMs)
{
    Track track;
    track.title = song.title;
    track.artist = song.artistName;
    track.album = song.albumTitle;
    track.artworkUrl = song.coverUrl;
    track.sourceKind = QStringLiteral("remote");
    track.origin = MelometaTag;
    track.sourceTag = MelometaTag;
    track.sourceUrl = recordingUrl(song.recordingId);
    track.catalogId = song.recordingId;
    track.artistCatalogId = song.artistId;
    track.albumCatalogId = song.albumReleaseId;
    if (durationMs > 0) {
        track.durationSeconds = static_cast<double>(durationMs) / 1000.0;
        track.durationText = LibraryScanner::formatDuration(track.durationSeconds);
    }
    return track;
}

catalog::CatalogItem songItem(const Track& track)
{
    catalog::CatalogItem item;
    item.catalogId = track.catalogId;
    item.type = catalog::ResourceType::Song;
    item.title = track.title;
    item.subtitle = track.artist;
    item.artworkUrl = track.artworkUrl;
    item.sourceUrl = track.sourceUrl;
    item.track = track;
    return item;
}

catalog::CatalogItem artistItem(const QString& artistId, const QString& name)
{
    catalog::CatalogItem item;
    item.catalogId = artistId;
    item.type = catalog::ResourceType::Artist;
    item.title = name;
    item.sourceUrl = artistUrl(artistId);
    item.artistTarget = catalog::ArtistPageTarget{{artistId, item.sourceUrl, name, MelometaTag}, {}};
    return item;
}

catalog::CatalogItem releaseItem(const ListedAlbum& album)
{
    catalog::CatalogItem item;
    item.catalogId = album.releaseId;
    item.type = catalog::ResourceType::Album;
    item.title = album.title;
    item.subtitle = album.artistName;
    item.artworkUrl = album.coverUrl;
    item.sourceUrl = releaseUrl(album.releaseId);
    item.collectionTarget =
        account::LibraryArtistIdentity{album.releaseId, item.sourceUrl, album.title, MelometaTag};
    return item;
}

catalog::CatalogItem releaseGroupItem(const ReleaseGroup& group)
{
    catalog::CatalogItem item;
    item.catalogId = group.id;
    item.type = catalog::ResourceType::Album;
    item.title = group.title;
    item.subtitle = group.artistName;
    item.artworkUrl = releaseGroupCoverUrl(group.id);
    item.sourceUrl = releaseGroupUrl(group.id);
    item.releaseDate = group.firstReleaseDate;
    item.collectionTarget = account::LibraryArtistIdentity{group.id, item.sourceUrl, group.title, MelometaTag};
    return catalog::withReleaseKind(std::move(item), group.kind);
}

} // namespace lmp::core::melometa
