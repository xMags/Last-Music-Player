#include "core/library/DriveConnection.h"

#include <QFileInfo>

namespace lmp::core {

bool isDriveConnected(const QString& path)
{
    QString folder = QFileInfo(path).path();
    while (!QFileInfo::exists(folder)) {
        const QString parent = QFileInfo(folder).path();
        if (parent == folder) {
            return false;
        }
        folder = parent;
    }
    return true;
}

} // namespace lmp::core
