#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// Read-only facts about the running application, for QML.
class AppInfo : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString displayName READ displayName CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    // The system and processor this build is for, such as "Windows x64".
    Q_PROPERTY(QString platform READ platform CONSTANT)

public:
    explicit AppInfo(QObject* parent = nullptr);

    [[nodiscard]] QString displayName() const;
    [[nodiscard]] QString version() const;
    [[nodiscard]] QString platform() const;

    // Puts "<name> <version> · <platform>" on the clipboard, for bug reports.
    Q_INVOKABLE void copyVersion() const;
};

} // namespace lmp::ui
