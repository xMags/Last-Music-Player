#pragma once

#include "core/addon/AddonClient.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/playback/TrackSourceResolver.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>

#include <memory>
#include <optional>

namespace lmp::core {
class PlayerController;
namespace db {
class TrackRepository;
} // namespace db
namespace mode {
class ModeService;
} // namespace mode
} // namespace lmp::core

namespace lmp::core::addon {

class AddonList;

// Remote songs in Addons mode. The addons are asked in the user's order; the
// first that has the same recording (matchingSongs) and can stream it plays
// it. What played a song is remembered until the app closes, so playing it
// again skips the search. The song is kept in the library's songs, as other
// remote songs are, so its plays are counted; the stream address is not.
// An addon's own song plays from that addon without a search, and is searched
// for like any other when that fails; an episode or a station is not.
//
// Failures: NotAvailable without an addon; NotFound when none has the song;
// Cancelled when the source changed meanwhile; else the last addon's.
//
// GUI thread only.
class AddonTrackSourceResolver final : public TrackSourceResolver {
public:
    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        mode::ModeService& mode;
        db::TrackRepository& tracks;
    };

    // How many songs of one addon are tried before the next is asked.
    static constexpr qsizetype MaxSongsPerAddon = 2;

    // Every dependency must outlive this object.
    explicit AddonTrackSourceResolver(Dependencies dependencies);
    ~AddonTrackSourceResolver() override;

    [[nodiscard]] QFuture<Result<TrackSource>> resolve(const Track& track) override;
    // Searches again: the remembered song just stopped working.
    [[nodiscard]] QFuture<Result<TrackSource>> refresh(const Track& track) override;

    // The address of a copy to keep, from an addon that allows it.
    [[nodiscard]] QFuture<Result<QUrl>> downloadUrl(const Track& track);

    // The addon's song that plays as `track`; nothing before one was found.
    [[nodiscard]] std::optional<AddonSongIdentity> playedAs(const Track& track) const;

    // Finds the song and has its addon get it ready, once per song until
    // forgetPrepared.
    void prepare(const Track& track);

    // Addons keep a prepared song only for a while, so each is prepared
    // again when it comes up anew.
    void forgetPrepared() { m_prepared.clear(); }

private:
    enum class Purpose { Play, Prepare, Download };
    struct Search;
    struct FoundSong {
        QString addonId;
        QString songId;
    };

    [[nodiscard]] QFuture<Result<TrackSource>> startSearch(const Track& track, Purpose purpose);
    void askNextAddon(const std::shared_ptr<Search>& search);
    void tryNextSong(const std::shared_ptr<Search>& search);
    void finish(Search& search, const QString& songId);
    // `addons`: those that could play a song of their own.
    void startWithKnownSong(Search& search, const QList<AddonConnection>& addons) const;

    Dependencies m_deps;
    // By the song's catalogSourceKey.
    QHash<QString, FoundSong> m_found;
    QSet<QString> m_prepared;
    // Answers arrive on its thread, and never after this object is gone.
    QObject m_context;
};

// Has the next songs of the queue made ready each time the song or the queue
// changes, while addons play (Capabilities::prepareUpcomingSongs).
//
// GUI thread only.
class AddonSongPreparer final : public QObject {
    Q_OBJECT

public:
    static constexpr qsizetype Lookahead = 2;

    // Every dependency must outlive this object.
    AddonSongPreparer(PlayerController& player, const mode::ModeService& mode, AddonTrackSourceResolver& resolver,
                      QObject* parent = nullptr);

private:
    void onStateChanged();
    void prepareUpcoming();

    PlayerController& m_player;
    const mode::ModeService& m_mode;
    AddonTrackSourceResolver& m_resolver;
};

} // namespace lmp::core::addon
