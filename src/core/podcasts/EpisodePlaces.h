#pragma once

#include "core/db/PodcastRepository.h"
#include "core/model/Track.h"
#include "core/podcasts/EpisodePlace.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

namespace lmp::core {
class UserDataOperationGate;
}

namespace lmp::core::podcasts {

// Where the listener stopped in the podcast episodes they played, for the
// source in use: each account has its own, and so have the addons.
//
// GUI thread only (the database's owner).
class EpisodePlaces final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        db::PodcastRepository& repository;
        UserDataOperationGate& gate;
        // The id of the account in use; empty while the addons are.
        std::function<QString()> account;
        // The system's when none is given.
        std::function<QDateTime()> now = {};
    };

    // The oldest places beyond this many are forgotten.
    static constexpr int MaxPlaces = 500;
    // While an episode plays its place is kept each time it moved this far.
    static constexpr double KeepEverySeconds = 15.0;

    // Everything in `dependencies` outlives this.
    explicit EpisodePlaces(Dependencies dependencies, QObject* parent = nullptr);

    // The latest first.
    [[nodiscard]] QList<db::HeardEpisode> all() const;
    // Every place by the address of its episode.
    [[nodiscard]] QHash<QString, EpisodePlace> byUrl() const;
    // Those in the middle of which the listener is, the latest first.
    [[nodiscard]] QList<Track> started() const;
    [[nodiscard]] std::optional<EpisodePlace> placeOf(const Track& episode) const;
    // Where playing it begins, in seconds.
    [[nodiscard]] double startOf(const Track& episode) const;

    // The place while it plays.
    void follow(const Track& episode, double positionSeconds, double durationSeconds);
    // The listener pauses, plays something else or closes the app: this very place counts.
    void keep(const Track& episode, double positionSeconds, double durationSeconds);
    // Says of an episode that it was played to its end, or not at all.
    void mark(const Track& episode, bool isPlayed);
    // What the account knows from other devices; a later place here stays.
    void takeIn(const QList<db::HeardEpisode>& heard);

signals:
    void changed();
    // The listener was here on this PC (not after takeIn).
    void kept(const lmp::core::db::HeardEpisode& heard);

private:
    void put(const Track& episode, EpisodePlace place);

    Dependencies m_deps;
    // The episode that plays and the place of it that was kept last.
    QString m_followedUrl;
    double m_followedSeconds = 0.0;
};

} // namespace lmp::core::podcasts
