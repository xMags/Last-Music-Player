#pragma once

#include "core/library/LikedIndex.h"
#include "core/account/AccountSessionState.h"
#include "core/account/UnshownPlaylistChanges.h"
#include "core/async/Result.h"
#include "core/model/Track.h"
#include "core/playback/AccountPlaybackSink.h"

#include <QFuture>
#include <QHash>
#include <QLatin1StringView>
#include <QList>
#include <QObject>
#include <QPromise>
#include <QString>

#include <deque>
#include <functional>
#include <memory>
#include <optional>

namespace lmp::core {
class UserDataOperationGate;
namespace db {
class AccountOutboxRepository;
class AccountRepository;
} // namespace db
namespace mode {
class ModeService;
}
} // namespace lmp::core

namespace lmp::core::account {

class AccountClient;
class AccountSessionService;
class MusicSyncService;

// What the user changes in the account library from this PC, in Account
// mode: likes and plays go through the outbox (stored here at once and sent
// by MusicSyncService, as earlier versions did), playlist edits go to the
// service, one after the other for each playlist, and the library is synced
// once they are done. Likes are optimistic: the stored song changes first and
// is put back when the change cannot be queued. Unliking a song also unlikes
// every other liked version of it (the same song by title and artist), as the
// reference client does.
//
// Failures of the service calls are reported through `failed` in words a
// user can read; a 401 goes to the session.
//
// Threading: GUI thread only.
class AccountLibraryEditor final : public QObject, public AccountPlaybackSink {
    Q_OBJECT

public:
    struct Dependencies {
        AccountClient& client;
        AccountSessionService& session;
        mode::ModeService& mode;
        db::AccountRepository& accounts;
        db::AccountOutboxRepository& outbox;
        MusicSyncService& sync;
        UserDataOperationGate& gate;
        // ISO 8601 UTC now and a new event id; the system's when empty.
        std::function<QString()> nowUtc;
        std::function<QString()> newEventId;
    };

    // The prefix of an account playlist's key ("account-playlist|<id>").
    static constexpr QLatin1StringView PlaylistKeyPrefix{"account-playlist|"};

    // Every dependency must outlive this object.
    explicit AccountLibraryEditor(Dependencies dependencies, QObject* parent = nullptr);

    // Account mode with a signed-in (or offline) account.
    [[nodiscard]] bool isActive() const;
    // An account song this editor keeps: active, and a remote song with a
    // server id and a source address that may be kept. The built-in service
    // has no place for its stations and podcasts among the songs.
    [[nodiscard]] bool handles(const Track& track) const;
    [[nodiscard]] static bool isAccountPlaylistKey(const QString& key);

    // The song's stored liked state (false when it is not cached).
    [[nodiscard]] bool isLiked(const Track& track) const;
    // The account's liked songs, indexed by id and by song name, so a copy of
    // a liked song that carries no account id (a downloaded file, a song sent
    // from another device) is found too; nothing while no account is in use.
    [[nodiscard]] std::optional<LikedIndex> likedIndex() const;
    // The account song `track` is a copy of (a downloaded file, a song sent
    // from another device), in the form the account edits take: by the
    // liked copy of the same song, else by its source address. Nothing when
    // no account is in use or none matches.
    [[nodiscard]] std::optional<Track> accountCopyOf(const Track& track) const;
    // Likes or unlikes the song. The new state, or nothing when refused.
    std::optional<bool> setLiked(const Track& track, bool liked);

    // Playlist edits on the service, followed by a library sync. A new
    // playlist's key once it exists.
    [[nodiscard]] QFuture<Result<QString>> createPlaylist(const QString& name, const QList<Track>& tracks = {});
    [[nodiscard]] QFuture<Result<void>> renamePlaylist(const QString& playlistKey, const QString& name);
    [[nodiscard]] QFuture<Result<void>> deletePlaylist(const QString& playlistKey);
    [[nodiscard]] QFuture<Result<void>> addToPlaylist(const QString& playlistKey, const Track& track);
    [[nodiscard]] QFuture<Result<void>> removeFromPlaylist(const QString& playlistKey, const QList<Track>& tracks);
    // Save to library for an album or playlist from the catalogue: a playlist
    // of the listener's own, filed under the collection's link (the service
    // tops up an existing copy of the same link). The saved copy's key, if
    // there is one; removing deletes that copy.
    [[nodiscard]] QFuture<Result<QString>> saveCollection(const QString& title, const QString& description,
                                                          const QList<Track>& tracks, const QString& sourceUrl);
    [[nodiscard]] std::optional<QString> savedCollectionKey(const QString& sourceUrl) const;
    [[nodiscard]] QFuture<Result<void>> removeSavedCollection(const QString& sourceUrl);

    // `tracks` is the playlist's whole new order, as its page shows it. Songs
    // added or removed here that the page cannot show yet stay so.
    [[nodiscard]] QFuture<Result<void>> replacePlaylist(const QString& playlistKey, const QList<Track>& tracks);

    // AccountPlaybackSink: a play of an account song that reached the history.
    // One of a station or podcast of the built-in service stays on this PC.
    bool recordAccountPlay(const Track& track, double positionSeconds) override;

signals:
    // A change could not be made; `message` says so in words a user can read.
    void failed(const QString& message);
    // The account's playlists, or one playlist's songs, changed.
    void playlistsChanged();
    void playlistChanged(const QString& playlistKey);

private:
    [[nodiscard]] std::optional<AccountOperationContext> writableContext() const;
    // A station or podcast of the built-in service.
    [[nodiscard]] bool isServiceBroadcast(const Track& track) const;
    [[nodiscard]] bool writeLike(const QString& owner, const Track& track, bool liked);

    struct PlaylistEdit {
        QString playlistKey;
        AccountOperationContext context;
        QString failureMessage;
        bool deletesPlaylist = false;
        UnshownPlaylistChanges::Changes songChanges;
        std::function<QFuture<Result<void>>()> send;
        std::shared_ptr<QPromise<Result<void>>> promise = std::make_shared<QPromise<Result<void>>>();
    };
    // One playlist's edits: one on its way to the service, the others in line.
    struct PlaylistEdits {
        std::deque<PlaylistEdit> waiting;
        bool needsSync = false;
    };

    // Sends the edit once the playlist's earlier ones are answered: a new
    // order names every song, so one that arrived late would undo a removal.
    // A failure is reported; the library syncs after the last edit in line.
    [[nodiscard]] QFuture<Result<void>> editPlaylist(PlaylistEdit edit);
    void sendEdit(const PlaylistEdit& edit);
    void finishEdit(const PlaylistEdit& edit, const Result<void>& result);
    void startNextEdit(const PlaylistEdit& finished);
    void reportRefusedEdit(const PlaylistEdit& edit, const Failure& failure);
    void syncAfterEdits(const PlaylistEdit& last);
    // The library is stored again: what a failed sync left unshown is shown.
    void forgetLateChanges();
    [[nodiscard]] QFuture<Result<void>> removeOneByOne(const QString& bearer, const QString& playlistId,
                                                       const QList<Track>& tracks);

    Dependencies m_deps;
    // By playlist key; only playlists with an edit under way.
    QHash<QString, PlaylistEdits> m_edits;
    UnshownPlaylistChanges m_unshown;
    // By playlist key: made on the service, but the sync after them failed.
    QHash<QString, UnshownPlaylistChanges::Changes> m_lateChanges;
};

} // namespace lmp::core::account
