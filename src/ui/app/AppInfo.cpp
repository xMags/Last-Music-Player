#include "ui/app/AppInfo.h"

#include "core/app/AppIdentity.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QSysInfo>

namespace lmp::ui {

namespace {

QString systemName()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("Linux");
#else
    return QSysInfo::productType();
#endif
}

// Qt's architecture names, in the words Windows uses for them.
QString processorName()
{
    const QString arch = QSysInfo::buildCpuArchitecture();
    if (arch == QLatin1String("x86_64")) {
        return QStringLiteral("x64");
    }
    if (arch == QLatin1String("arm64")) {
        return QStringLiteral("Arm64");
    }
    if (arch == QLatin1String("i386")) {
        return QStringLiteral("x86");
    }
    return arch;
}

} // namespace

AppInfo::AppInfo(QObject* parent)
    : QObject(parent)
{
}

QString AppInfo::displayName() const
{
    return core::AppIdentity::displayName();
}

QString AppInfo::version() const
{
    return core::AppIdentity::version();
}

QString AppInfo::platform() const
{
    return systemName() + QLatin1Char(' ') + processorName();
}

void AppInfo::copyVersion() const
{
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard == nullptr) {
        return;
    }
    clipboard->setText(QStringLiteral("%1 %2 \u00B7 %3").arg(displayName(), version(), platform()));
}

} // namespace lmp::ui
