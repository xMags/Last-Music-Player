#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/catalog/CatalogModels.h"
#include "core/melometa/SongList.h"
#include "core/model/Track.h"

#include <QLatin1StringView>
#include <QString>
#include <QtGlobal>

// What Melometa finds, in the form the app's lists and pages show.
namespace lmp::core::melometa {

// The source tag of everything Melometa finds (Track::sourceTag, the
// provider of an artist or album identity).
inline constexpr QLatin1StringView MelometaTag{"melometa"};

// How far one part of a search or a page is.
enum class Progress {
    // Still being asked for.
    Waiting,
    Done,
    // The service did not answer; asking again may work.
    Failed,
};

[[nodiscard]] bool isMelometa(const account::LibraryArtistIdentity& identity);

// A song found online or in the list. `durationMs` is 0 when not known.
[[nodiscard]] Track trackOf(const ListedSong& song, qint64 durationMs = 0);
// A song as a card.
[[nodiscard]] catalog::CatalogItem songItem(const Track& track);
[[nodiscard]] catalog::CatalogItem artistItem(const QString& artistId, const QString& name);
// An album by one of its releases, as the list and the song search name it.
[[nodiscard]] catalog::CatalogItem releaseItem(const ListedAlbum& album);

struct ReleaseGroup {
    QString id;
    QString title;
    QString artistName;
    // "2013-05-17", "2013" or empty.
    QString firstReleaseDate;
    catalog::ReleaseKind kind = catalog::ReleaseKind::None;
};

// An album by its release group: every edition of it together.
[[nodiscard]] catalog::CatalogItem releaseGroupItem(const ReleaseGroup& group);

} // namespace lmp::core::melometa
