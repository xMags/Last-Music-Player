#pragma once

#include "core/db/SavedStationRepository.h"

#include <QList>
#include <QObject>
#include <QString>

namespace lmp::core::stations {
class SavedStations;
}

namespace lmp::ui {

class ToastQueue;

// Says that a radio station was saved or taken out, wherever its heart was
// pressed, and offers to put back one that was taken out.
//
// GUI thread only.
class SavedStationToasts final : public QObject {
    Q_OBJECT

public:
    // Both outlive this.
    SavedStationToasts(core::stations::SavedStations& stations, ToastQueue& toasts, QObject* parent = nullptr);

private:
    struct Removal {
        QString actionId;
        core::db::SavedStation station;
    };

    void show(const core::db::SavedStation& station, bool isSaved);
    void undo(const QString& actionId);

    core::stations::SavedStations& m_stations;
    ToastQueue& m_toasts;
    // Those whose toast may still offer Undo, oldest first.
    QList<Removal> m_removals;
    int m_nextRemoval = 1;
};

} // namespace lmp::ui
