#pragma once

#include "core/model/Track.h"

#include <QHash>
#include <QList>
#include <QString>

#include <memory>

namespace lmp::core::account {

// Songs put into or taken out of account playlists here that the stored
// copies, and so the pages, may not show yet. A new order names every song of
// a playlist: sent as the page shows it, it would undo these changes.
//
// Threading: GUI thread only.
class UnshownPlaylistChanges {
public:
    enum class Kind { Added, Removed };

    struct SongChange {
        Track song;
        Kind kind = Kind::Added;
        // The service did not make the change.
        bool isRefused = false;
    };
    // Shared: an order waiting for its turn learns of a refusal meanwhile.
    using Changes = QList<std::shared_ptr<SongChange>>;

    [[nodiscard]] static Changes changesOf(const QList<Track>& songs, Kind kind);
    // `shown` with `changes` made to it; songs it lacks go last, oldest change first.
    [[nodiscard]] static QList<Track> appliedTo(QList<Track> shown, const Changes& changes);

    void remember(const QString& playlistKey, const Changes& changes);
    [[nodiscard]] Changes of(const QString& playlistKey) const { return m_changes.value(playlistKey); }
    void refuse(const QString& playlistKey, const Changes& changes);
    void forget(const QString& playlistKey, const Changes& changes);

private:
    // By playlist key, oldest first; only playlists with such changes.
    QHash<QString, Changes> m_changes;
};

} // namespace lmp::core::account
