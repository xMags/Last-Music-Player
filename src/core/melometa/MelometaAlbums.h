#pragma once

#include "core/async/Result.h"
#include "core/library/AlbumLookup.h"
#include "core/melometa/MelometaClient.h"

#include <QFuture>
#include <QObject>

namespace lmp::core::melometa {

class SongListStore;

// Finds the album a music file belongs to, for its cover and name. Only an
// album that is certainly the one meant is given: the same album name and
// artist, or for a file that names no album the same song and artist. A wrong
// cover is worse than none.
//
// The song list on this PC is asked first, then the online services.
//
// GUI thread only, where futures finish. `list` and `client` outlive this.
class MelometaAlbums final : public QObject {
    Q_OBJECT

public:
    using Outcome = Result<FoundAlbum>;

    MelometaAlbums(SongListStore& list, MelometaClient& client, QObject* parent = nullptr);

    // Fails with NotFound when no album is certain.
    [[nodiscard]] QFuture<Outcome> find(const AlbumLookup& wanted);

private:
    [[nodiscard]] QFuture<Outcome> searchAlbums(const AlbumLookup& wanted);
    [[nodiscard]] QFuture<Outcome> searchSongs(const AlbumLookup& wanted);

    SongListStore& m_list;
    MelometaClient& m_client;
};

} // namespace lmp::core::melometa
