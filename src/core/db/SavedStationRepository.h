#pragma once

#include "core/async/Result.h"
#include "core/db/Database.h"
#include "core/model/Track.h"

#include <QDateTime>
#include <QList>
#include <QSet>
#include <QString>

namespace lmp::core::db {

struct SavedStation {
    // Names the station whichever addon it came from (SavedStations::keyOf).
    QString key;
    Track station;
    QDateTime savedAt;

    friend bool operator==(const SavedStation&, const SavedStation&) = default;
};

// The radio stations the listener saved (the SavedStations table). They are
// kept apart from the songs, so they never show up in the library.
//
// Not thread-safe. It works on the database's connection and belongs to the
// database's owner thread; that Database must outlive it.
class SavedStationRepository {
public:
    explicit SavedStationRepository(Database& database);

    // Replaces what was saved under the same key.
    [[nodiscard]] Result<void> save(const SavedStation& station);
    [[nodiscard]] Result<void> remove(const QString& key);
    // The first one saved first.
    [[nodiscard]] QList<SavedStation> load();
    [[nodiscard]] QSet<QString> keys();

    // Stations among the liked songs, from before they were kept apart; the
    // first one liked first.
    [[nodiscard]] QList<Track> likedStations();
    [[nodiscard]] Result<void> clearLikesOfStations();

private:
    SqliteConnection& m_connection;
};

} // namespace lmp::core::db
