#pragma once

#include "core/db/SavedStationRepository.h"
#include "core/model/Track.h"

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

namespace lmp::core {
class UserDataOperationGate;
}

namespace lmp::core::stations {

// The radio stations the listener keeps, on this PC in every mode: the heart
// of a station puts it here and not among the liked songs.
//
// GUI thread only (the database's owner).
class SavedStations final : public QObject {
    Q_OBJECT

public:
    using Clock = std::function<QDateTime()>;

    // Both outlive this. The clock is the system's when none is given.
    SavedStations(db::SavedStationRepository& repository, UserDataOperationGate& gate, Clock now = {},
                  QObject* parent = nullptr);

    // Saves the stations that earlier versions kept among the liked songs, and
    // takes them out of there. Call once at launch.
    void adoptLikedStations();

    // In the order they were saved in, so that each keeps its place.
    [[nodiscard]] QList<Track> stations() const;
    // Tells for many stations at once whether each is saved now.
    [[nodiscard]] std::function<bool(const Track&)> lookup() const;

    // Saves the station or takes it out. The new state, or nothing when refused.
    std::optional<bool> toggle(const Track& station);
    // Puts one back that was taken out, in its old place.
    void restore(const db::SavedStation& station);

    // The same for one station whichever addon it was found through; empty for
    // what is no station.
    [[nodiscard]] static QString keyOf(const Track& station);

signals:
    void changed(const lmp::core::db::SavedStation& station, bool isSaved);

private:
    [[nodiscard]] std::optional<db::SavedStation> find(const QString& key) const;
    [[nodiscard]] bool save(const db::SavedStation& station);
    [[nodiscard]] bool remove(const db::SavedStation& station);

    db::SavedStationRepository& m_repository;
    UserDataOperationGate& m_gate;
    const Clock m_now;
};

} // namespace lmp::core::stations
