#include "core/stations/SavedStations.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/library/UserDataOperationGate.h"
#include "core/model/CatalogSourceKey.h"
#include "core/radiometa/StationList.h"

#include <algorithm>
#include <utility>

namespace lmp::core::stations {

SavedStations::SavedStations(db::SavedStationRepository& repository, UserDataOperationGate& gate, Clock now,
                             QObject* parent)
    : QObject(parent)
    , m_repository(repository)
    , m_gate(gate)
    , m_now(now ? std::move(now) : Clock([] { return QDateTime::currentDateTime(); }))
{
}

void SavedStations::adoptLikedStations()
{
    const QList<Track> liked = m_repository.likedStations();
    if (liked.isEmpty()) {
        return;
    }
    const std::function<bool(const Track&)> isSaved = lookup();
    QDateTime when = m_now();
    for (const Track& station : liked) {
        // Each a little later, so that they keep their order.
        when = when.addMSecs(1);
        if (!isSaved(station) && !m_repository.save({.key = keyOf(station), .station = station, .savedAt = when})) {
            return; // the likes stay for the next launch
        }
    }
    // Refused, they are found again at the next launch, and are saved already.
    (void)m_repository.clearLikesOfStations();
}

QList<Track> SavedStations::stations() const
{
    QList<Track> stations;
    for (const db::SavedStation& saved : m_repository.load()) {
        stations.append(saved.station);
        stations.last().liked = true;
    }
    return stations;
}

std::function<bool(const Track&)> SavedStations::lookup() const
{
    return [keys = m_repository.keys()](const Track& station) { return keys.contains(keyOf(station)); };
}

std::optional<bool> SavedStations::toggle(const Track& station)
{
    const QString key = keyOf(station);
    if (key.isEmpty()) {
        return std::nullopt;
    }
    if (const std::optional<db::SavedStation> saved = find(key)) {
        return remove(*saved) ? std::optional(false) : std::nullopt;
    }
    return save({.key = key, .station = station, .savedAt = m_now()}) ? std::optional(true) : std::nullopt;
}

void SavedStations::restore(const db::SavedStation& station)
{
    if (!find(station.key)) {
        (void)save(station);
    }
}

QString SavedStations::keyOf(const Track& station)
{
    if (!addon::isStation(station)) {
        return {};
    }
    return radiometa::directoryStationId(station).value_or(catalogSourceKey(station));
}

std::optional<db::SavedStation> SavedStations::find(const QString& key) const
{
    const QList<db::SavedStation> stations = m_repository.load();
    const auto found = std::ranges::find(stations, key, &db::SavedStation::key);
    return found == stations.cend() ? std::nullopt : std::optional(*found);
}

bool SavedStations::save(const db::SavedStation& station)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease || !m_repository.save(station)) {
        return false;
    }
    emit changed(station, true);
    return true;
}

bool SavedStations::remove(const db::SavedStation& station)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease || !m_repository.remove(station.key)) {
        return false;
    }
    emit changed(station, false);
    return true;
}

} // namespace lmp::core::stations
