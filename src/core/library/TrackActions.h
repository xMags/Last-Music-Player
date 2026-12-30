#pragma once

#include <functional>
#include <QList>
#include <QObject>
#include <QString>

#include "core/async/Result.h"
#include "core/model/Track.h"

namespace lmp::core {
class PlayerController;
class UserDataOperationGate;
} // namespace lmp::core

namespace lmp::core::db {
class CollectionRepository;
class GroupQueries;
class TrackRepository;
} // namespace lmp::core::db

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::core::account {
class AccountLibraryEditor;
}

namespace lmp::core::stations {
class SavedStations;
}

namespace lmp::core {

class MissingFiles;

// What a song's menu, row buttons and keys can do with it: play it (in its
// list, next, at the end of the queue), like it, add it to or remove it from
// a playlist, and open its album or artist. Each action first asks the
// mode's Capabilities whether it applies to this song (a song with no file
// on this PC plays only where remote songs can stream), as the menu does.
//
// Likes and playlists of songs on this PC are the local library's. In
// Account mode an account song's like goes to the account (through the
// outbox), and account playlists ("account-playlist|<id>") are edited on the
// service; those edits finish later and their own change signals follow.
// A radio station is no song: its heart saves it among the listener's
// stations on this PC, in every mode.
// Opening a page is reported through signals for the navigation to follow.
//
// GUI thread only (the database's owner).
class TrackActions : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        PlayerController& player;
        db::TrackRepository& tracks;
        db::CollectionRepository& collections;
        db::GroupQueries& groups;
        const mode::ModeService& mode;
        UserDataOperationGate& gate;
        // Account songs and playlists in Account mode; without it they
        // cannot be kept here.
        account::AccountLibraryEditor* account = nullptr;
        // Without it radio stations have no heart.
        stations::SavedStations* savedStations = nullptr;
        // Without it a song whose file is gone is found out by the player.
        MissingFiles* missingFiles = nullptr;
    };

    // Every dependency must outlive this object.
    explicit TrackActions(const Dependencies& dependencies, QObject* parent = nullptr);

    // Whether the song can play in the current mode: songs on this PC
    // always, others where remote songs stream.
    [[nodiscard]] bool canPlay(const Track& track) const;
    // The song cannot play only because the mode finds music without playing
    // it: asking to play it emits playbackSourceNeeded.
    [[nodiscard]] bool needsPlaybackSource(const Track& track) const;
    // The mode plays only songs on this PC, and offers to add a source.
    [[nodiscard]] bool asksForPlaybackSource() const;
    // Whether the song can be liked or put in a playlist here.
    [[nodiscard]] bool canKeep(const Track& track) const;
    // Whether a mix can start from the song: a remote song where mixes play.
    [[nodiscard]] bool canStartMix(const Track& track) const;
    // Whether a link to the song can be made: Account mode, a song the
    // account can hold. Not to a station or podcast.
    [[nodiscard]] bool canShare(const Track& track) const;
    // Where Go to artist and Go to album lead: an online page (the catalogue
    // for an account song; in Addons mode the page an addon or Melometa named
    // for the song) or the library's own page.
    enum class PageSource { Library, Catalogue, Provider };
    [[nodiscard]] PageSource artistPageSource(const Track& track) const;
    [[nodiscard]] PageSource albumPageSource(const Track& track) const;
    // Whether there is a page to go to: a song Melometa found that is not in
    // the library has only the pages Melometa names, and one from an addon's
    // Home row none, as it names its artist and album in words only.
    [[nodiscard]] bool canOpenArtist(const Track& track) const;
    [[nodiscard]] bool canOpenAlbum(const Track& track) const;

    // Plays the song with `context` as the list around it (the song alone
    // when the context is empty). A song whose file is gone leaves what plays
    // alone and emits fileMissing.
    bool play(const Track& track, const QList<Track>& context = {});
    bool playNext(const Track& track);
    bool addToQueue(const Track& track);
    // A whole list (a collection page's Shuffle and selection bar). Songs
    // that cannot play here are left out; false when none can.
    // Plays the list from its first song that can play.
    bool playList(const QList<Track>& tracks);
    // The whole list right after the current song, in its order.
    bool playAllNext(const QList<Track>& tracks);
    bool shufflePlay(const QList<Track>& tracks);
    bool addAllToQueue(const QList<Track>& tracks);

    // Likes or unlikes the song; the new state, or nothing when refused.
    std::optional<bool> toggleLike(const Track& track);
    // Whether the song is liked now, whatever copy of it this is: in Account
    // mode by the account's likes (another version of the same song counts,
    // as the heart shows it), else, and for this PC's own files, by the
    // library's flag. A song's own `liked` field can be stale or missing (a
    // download, a song another device sent), so it is not trusted. A station
    // is liked when it is saved.
    [[nodiscard]] bool isLiked(const Track& track);
    // The same check for many songs at once: the account's likes are read once.
    [[nodiscard]] std::function<bool(const Track&)> likedLookup();

    // The same songs with their hearts as they are now.
    [[nodiscard]] QList<Track> withLikes(QList<Track> tracks);

    // The radio stations the listener saved, in that order; one whose addon is
    // not in use is unavailable.
    [[nodiscard]] QList<Track> savedStations() const;

    // The user's own playlists, newest first (title and key in sourceUrl).
    [[nodiscard]] QList<Track> playlists();
    // Which of `all` (every stored playlist) are the user's own now: the
    // account's only while its account is in use (`accountActive`).
    [[nodiscard]] static QList<Track> ownPlaylists(const QList<Track>& all, bool accountActive);
    [[nodiscard]] bool accountPlaylistsActive() const;
    Result<void> addToPlaylist(const Track& track, const QString& playlistKey);
    // A new playlist with the song in it; its key.
    Result<QString> addToNewPlaylist(const Track& track, const QString& name);
    Result<void> removeFromPlaylist(const Track& track, const QString& playlistKey);
    // Several songs of a playlist page at once; all or nothing.
    Result<void> removeAllFromPlaylist(const QList<Track>& tracks, const QString& playlistKey);
    Result<void> moveToPlaylist(const QList<Track>& tracks, const QString& fromKey, const QString& toKey);
    // `tracks` is the playlist's whole new order.
    Result<void> reorderPlaylist(const QString& playlistKey, const QList<Track>& tracks);

    void openAlbum(const Track& track);
    void openArtist(const Track& track);
    // Plays the song alone and fills the queue with songs like it (the
    // autoplay service follows mixRequested).
    void startMix(const Track& track);
    // Makes and copies a link to the song (the share controller follows
    // shareRequested).
    void share(const Track& track);

signals:
    // A song was asked to play, and nothing here can play it yet
    // (Capabilities::offerPlaybackSource).
    void playbackSourceNeeded();
    // A song was asked to play or queue, and its file is gone.
    void fileMissing(const lmp::core::Track& track);
    void likedChanged(const QString& sourceKey, bool liked);
    void savedStationsChanged();
    // A song went to the queue by playNext or addToQueue.
    void queued(const lmp::core::Track& track);
    // A song was just liked (for the automatic downloads).
    void songLiked(const lmp::core::Track& track);
    void playlistsChanged();
    void playlistChanged(const QString& playlistKey);
    void albumRequested(const lmp::core::Track& track);
    void artistRequested(const lmp::core::Track& track);
    void mixRequested(const lmp::core::Track& track);
    void shareRequested(const lmp::core::Track& track);
    // Share was asked for a song that cannot be shared, and why (a line for
    // the listener).
    void shareRefused(const QString& reason);

private:
    // A station or podcast of the built-in service: not in its catalogue.
    [[nodiscard]] bool isServiceBroadcast(const Track& track) const;
    [[nodiscard]] bool libraryHasPageOf(const Track& track) const;
    // The song's library row, written first when it has none.
    [[nodiscard]] Result<qint64> persist(const Track& track);
    // The rows of songs read from the library (rowId set); empty when any lacks one.
    [[nodiscard]] static QList<qint64> rowIds(const QList<Track>& tracks);
    [[nodiscard]] QList<Track> playable(const QList<Track>& tracks) const;
    // Reports playbackSourceNeeded when that is why none of them plays.
    void reportUnplayable(const QList<Track>& tracks);
    // Looks for the song's file now.
    [[nodiscard]] bool isFileGone(const Track& track) const;
    // Reports why the song does not play, when it does not.
    [[nodiscard]] bool refuses(const Track& track);
    // Without the songs already known to have lost their file.
    [[nodiscard]] QList<Track> withoutMissing(const QList<Track>& tracks) const;

    PlayerController& m_player;
    db::TrackRepository& m_tracks;
    db::CollectionRepository& m_collections;
    db::GroupQueries& m_groups;
    const mode::ModeService& m_mode;
    UserDataOperationGate& m_gate;
    account::AccountLibraryEditor* m_account = nullptr;
    stations::SavedStations* m_savedStations = nullptr;
    MissingFiles* m_missingFiles = nullptr;
};

} // namespace lmp::core
