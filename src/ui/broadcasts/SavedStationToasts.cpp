#include "ui/broadcasts/SavedStationToasts.h"

#include "core/stations/SavedStations.h"
#include "ui/toasts/ToastQueue.h"

#include <QLatin1StringView>

#include <algorithm>

namespace lmp::ui {

namespace {

constexpr QLatin1StringView kUndoPrefix{"station-undo-"};

} // namespace

SavedStationToasts::SavedStationToasts(core::stations::SavedStations& stations, ToastQueue& toasts, QObject* parent)
    : QObject(parent)
    , m_stations(stations)
    , m_toasts(toasts)
{
    connect(&m_stations, &core::stations::SavedStations::changed, this, &SavedStationToasts::show);
    connect(&m_toasts, &ToastQueue::actionTriggered, this, &SavedStationToasts::undo);
}

void SavedStationToasts::show(const core::db::SavedStation& station, bool isSaved)
{
    if (isSaved) {
        m_toasts.show(tr("Saved to your stations"));
        return;
    }
    const QString actionId = kUndoPrefix + QString::number(m_nextRemoval++);
    m_removals.append({.actionId = actionId, .station = station});
    // No more can still be on screen than the toasts that show at once.
    while (m_removals.size() > ToastQueue::kMaxVisible) {
        m_removals.removeFirst();
    }
    m_toasts.show(tr("Removed from your stations"), false, tr("Undo"), actionId);
}

void SavedStationToasts::undo(const QString& actionId)
{
    const auto removal = std::ranges::find(m_removals, actionId, &Removal::actionId);
    if (removal == m_removals.end()) {
        return;
    }
    const core::db::SavedStation station = removal->station;
    m_removals.erase(removal);
    m_stations.restore(station);
}

} // namespace lmp::ui
