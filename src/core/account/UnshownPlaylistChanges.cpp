#include "core/account/UnshownPlaylistChanges.h"

#include <algorithm>

namespace lmp::core::account {

UnshownPlaylistChanges::Changes UnshownPlaylistChanges::changesOf(const QList<Track>& songs, Kind kind)
{
    Changes changes;
    for (const Track& song : songs) {
        changes.append(std::make_shared<SongChange>(SongChange{.song = song, .kind = kind}));
    }
    return changes;
}

QList<Track> UnshownPlaylistChanges::appliedTo(QList<Track> shown, const Changes& changes)
{
    // Only a song's last change counts: one taken out and put back keeps its shown place.
    QHash<QString, std::shared_ptr<SongChange>> lastChanges;
    for (const std::shared_ptr<SongChange>& change : changes) {
        if (!change->isRefused) {
            lastChanges.insert(change->song.remoteId, change);
        }
    }

    shown.removeIf([&lastChanges](const Track& song) {
        const std::shared_ptr<SongChange> last = lastChanges.value(song.remoteId);
        return last && last->kind == Kind::Removed;
    });
    for (const std::shared_ptr<SongChange>& change : changes) {
        const QString& id = change->song.remoteId;
        const bool isLast = lastChanges.value(id) == change;
        if (isLast && change->kind == Kind::Added
            && std::ranges::find(shown, id, &Track::remoteId) == shown.end()) {
            shown.append(change->song);
        }
    }
    return shown;
}

void UnshownPlaylistChanges::remember(const QString& playlistKey, const Changes& changes)
{
    if (!changes.isEmpty()) {
        m_changes[playlistKey].append(changes);
    }
}

void UnshownPlaylistChanges::refuse(const QString& playlistKey, const Changes& changes)
{
    for (const std::shared_ptr<SongChange>& change : changes) {
        change->isRefused = true;
    }
    forget(playlistKey, changes);
}

void UnshownPlaylistChanges::forget(const QString& playlistKey, const Changes& changes)
{
    const auto remembered = m_changes.find(playlistKey);
    if (remembered == m_changes.end()) {
        return;
    }
    remembered->removeIf([&changes](const std::shared_ptr<SongChange>& change) { return changes.contains(change); });
    if (remembered->isEmpty()) {
        m_changes.erase(remembered);
    }
}

} // namespace lmp::core::account
