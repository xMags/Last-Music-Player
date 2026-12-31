#include <QByteArray>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QImage>
#include <QLocale>
#include <QProcess>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWheelEvent>
#include <QWindow>
#include <QtConcurrentRun>
#include <QtEnvironmentVariables>
#include <QtQml/qqmlextensionplugin.h>

#include <algorithm>

#include "app/CompositionRoot.h"
#include "app/SmoothnessProbe.h"
#include "core/app/AppIdentity.h"
#include "core/app/AppPaths.h"
#include "core/language/AppLanguage.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "platform/windows/WindowsSingleInstance.h"
#include "platform/windows/WindowsStartMenuEntry.h"
#include "ui/theme/TextStyles.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// How this copy was started, to start the next one the same way.
struct LaunchCommand {
    QString program;
    QStringList arguments;
};

// What a link's handler starts the app with (installer/LastMusicPlayer.iss).
constexpr QLatin1StringView LinkOption("--link=");

int runApp(int argc, char* argv[], LaunchCommand& command);

} // namespace

int main(int argc, char* argv[])
{
    LaunchCommand command;
    const int exitCode = runApp(argc, argv, command);
    if (exitCode != lmp::app::CompositionRoot::RestartExitCode) {
        return exitCode;
    }
    // Everything is saved and the single-instance lock is free again, so the
    // new copy opens instead of bringing this one to the front.
    return QProcess::startDetached(command.program, command.arguments) ? 0 : 1;
}

namespace {

// The link this copy was started with, taken out of its arguments: a restart
// must not follow it again. Empty when there is none.
QString takeLink(QStringList& arguments)
{
    const auto isLink = [](const QString& argument) { return argument.startsWith(LinkOption); };
    const auto found = std::ranges::find_if(arguments, isLink);
    const QString link = found == arguments.end() ? QString() : found->sliced(LinkOption.size());
    arguments.removeIf(isLink);
    return link;
}

// The language chosen in Settings, or the best of the languages Windows lists.
void useChosenLanguage()
{
    namespace language = lmp::core::language;
    const lmp::core::SettingsStore settings(lmp::core::AppPaths::forCurrentUser().settingsFile());
    language::useLanguage(language::languageFor(settings.string(lmp::core::settings::keys::AppLanguage),
                                                QLocale::system().uiLanguages()));
    QGuiApplication::setLayoutDirection(language::currentLanguage().direction);
}

#ifndef NDEBUG
// Scrolls the open page down to `offset`, for a review.
void scrollForReview(QQuickWindow& window, qreal offset)
{
    auto* scroller = window.findChild<QQuickItem*>(QStringLiteral("pageScroller"));
    if (scroller == nullptr) {
        return;
    }
    if (!scroller->property("pageScrollsItself").toBool()) {
        const qreal furthest = scroller->property("contentHeight").toReal() - scroller->height();
        scroller->setProperty("contentY", qBound(0.0, offset, qMax(0.0, furthest)));
        return;
    }
    // A list that scrolls itself holds its place until the wheel turns: 100 pixels a notch.
    constexpr qreal NotchAngle = 120;
    constexpr qreal NotchPixels = 100;
    const QPoint angle(0, qRound(-offset / NotchPixels * NotchAngle));
    const QPointF at = scroller->mapToScene(QPointF(scroller->width() / 2, scroller->height() / 2));
    QWheelEvent wheel(at, window.mapToGlobal(at), QPoint(), angle, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&window, &wheel);
}
#endif

int runApp(int argc, char* argv[], LaunchCommand& command)
{
    // Reserve a small atlas for shared textures before Qt starts its render
    // thread. Large covers keep their own textures at the original resolution.
    if (!qEnvironmentVariableIsSet("QSG_ATLAS_WIDTH") && !qEnvironmentVariableIsSet("QSG_ATLAS_HEIGHT")) {
        constexpr auto atlasSide = "512";
        qputenv("QSG_ATLAS_WIDTH", atlasSide);
        qputenv("QSG_ATLAS_HEIGHT", atlasSide);
    }

    QGuiApplication app(argc, argv);
    command = {.program = QCoreApplication::applicationFilePath(), .arguments = QCoreApplication::arguments().mid(1)};
    const QString link = takeLink(command.arguments);
    QCoreApplication::setApplicationName(lmp::core::AppIdentity::displayName());
    QCoreApplication::setApplicationVersion(lmp::core::AppIdentity::version());

    // Claimed before any service exists: a second copy must not open the
    // database (which resets its account context), the download list or the
    // settings of the copy that is already running. Held until exit.
    // Developer runs share nothing with that copy, nor with each other when
    // their data folders differ.
    QString instanceName = lmp::core::AppIdentity::singleInstanceMutexName();
    if (lmp::core::AppPaths::developerDataRoot()) {
        const QString dataFolder = QDir(lmp::core::AppPaths::forCurrentUser().root()).absolutePath().toLower();
        const QByteArray folderId = QCryptographicHash::hash(dataFolder.toUtf8(), QCryptographicHash::Sha256).toHex();
        instanceName += QStringLiteral(".Developer.") + QString::fromLatin1(folderId);
    }
    lmp::platform::windows::WindowsSingleInstance singleInstance(instanceName,
                                                                 lmp::core::AppIdentity::displayName());
    if (!singleInstance.tryAcquire()) {
        // Another copy is running: bring it to the front and leave.
        singleInstance.activateExistingWindow(link);
        return 0;
    }

    // Before the root: its view models make the first texts.
    useChosenLanguage();
#ifndef NDEBUG
    // For reviewing the mirrored layout with English texts.
    if (QCoreApplication::arguments().contains(QStringLiteral("--right-to-left"))) {
        QGuiApplication::setLayoutDirection(Qt::RightToLeft);
    }
#endif

    lmp::app::CompositionRoot root;

    // Text drawn by Windows' own rasteriser (DirectWrite), hinted to the
    // pixel grid as in other Windows apps. The Qt kit's text fixes render it
    // in grayscale with DirectWrite's contrast and gamma correction (stock Qt
    // falls back to ClearType here). Distance fields, Qt's default, read soft
    // at 125% and 150%. Large text is drawn from its outlines instead
    // (AppText.qml). Must be set before any window or text item exists.
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);
    // A see-through surface when Settings asks for Mica or Acrylic. Before
    // the window exists.
    root.prepareWindowSurface();
    // Text without a theme font takes the theme's text face and is hinted as
    // the theme's fonts are (TextStyles.cpp).
    QFont defaultFont = QGuiApplication::font();
    defaultFont.setFamily(lmp::ui::FontFamilies::resolve().text);
    defaultFont.setHintingPreference(QFont::PreferVerticalHinting);
    QGuiApplication::setFont(defaultFont);

    // Declared after the root so it is destroyed first: QML never outlives
    // the services behind it.
    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    root.attachEngine(engine);
    engine.loadFromModule("LastMusicPlayer", "Main");
    if (!root.showMainWindow(engine)) {
        return 1;
    }
    if (auto* window = qobject_cast<QWindow*>(engine.rootObjects().constFirst())) {
        singleInstance.markMainWindow(static_cast<quintptr>(window->winId()));
    }
    if (!link.isEmpty()) {
        root.openLink(link);
    }

#ifndef NDEBUG
    // For reviewing the welcome flow without a new account.
    if (QCoreApplication::arguments().contains(QStringLiteral("--show-welcome"))) {
        root.showWelcomeForReview();
    }
    // More time for a search before the steps below, in milliseconds.
    int reviewWaitMs = 0;
    if (const qsizetype at = QCoreApplication::arguments().indexOf(QStringLiteral("--review-wait"));
        at >= 0 && at + 1 < QCoreApplication::arguments().size()) {
        reviewWaitMs = QCoreApplication::arguments().at(at + 1).toInt();
    }
    // For reviewing a page without clicking to it.
    if (const qsizetype at = QCoreApplication::arguments().indexOf(QStringLiteral("--open-view"));
        at >= 0 && at + 1 < QCoreApplication::arguments().size()) {
        // Once the window has drawn, as a click would.
        QTimer::singleShot(5000 + reviewWaitMs, &app, [&root, view = QCoreApplication::arguments().at(at + 1)]() {
            root.showViewForReview(view);
        });
    }
    // For reviewing a screen as drawn: saves the window's own rendering to
    // the file named after --grab once the page has settled, then leaves.
    if (const qsizetype at = QCoreApplication::arguments().indexOf(QStringLiteral("--grab"));
        at >= 0 && at + 1 < QCoreApplication::arguments().size()) {
        const QString file = QCoreApplication::arguments().at(at + 1);
        // Out of sight or with the display off no frames run, and layout and icons take a few
        // to settle: each grab renders one, and the last is saved.
        constexpr int GrabCount = 4;
        constexpr int GrabGapMs = 400;
        for (int grab = 0; grab < GrabCount; ++grab) {
            const bool isLast = grab == GrabCount - 1;
            QTimer::singleShot(11000 + 2 * reviewWaitMs + grab * GrabGapMs, &app, [&engine, file, isLast]() {
                const QList<QObject*> roots = engine.rootObjects();
                auto* window = roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(roots.constFirst());
                const QImage picture = window == nullptr ? QImage() : window->grabWindow();
                if (!isLast) {
                    return;
                }
                if (!picture.save(file)) {
                    qWarning("Could not save the grab to %s", qPrintable(file));
                }
                QCoreApplication::quit();
            });
        }
    }
    // For reviewing a page further down: scrolls it by that many pixels once
    // the page is open (after --open-view), before --grab saves it.
    if (const qsizetype at = QCoreApplication::arguments().indexOf(QStringLiteral("--scroll"));
        at >= 0 && at + 1 < QCoreApplication::arguments().size()) {
        const qreal offset = QCoreApplication::arguments().at(at + 1).toDouble();
        QTimer::singleShot(8000 + 2 * reviewWaitMs, &app, [&engine, offset]() {
            const QList<QObject*> roots = engine.rootObjects();
            auto* window = roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(roots.constFirst());
            if (window != nullptr) {
                scrollForReview(*window, offset);
            }
        });
    }
    // For finding what stutters: walks through the steps named after --measure
    // ("home,scroll,hover"), logs how each was drawn, then leaves.
    if (const qsizetype at = QCoreApplication::arguments().indexOf(QStringLiteral("--measure"));
        at >= 0 && at + 1 < QCoreApplication::arguments().size()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            auto* probe = new lmp::app::SmoothnessProbe(
                *window, QCoreApplication::arguments().at(at + 1).split(QLatin1Char(',')),
                [&root](const QString& view) { root.showViewForReview(view); }, &app);
            QTimer::singleShot(4000 + reviewWaitMs, probe, [probe]() { probe->start(); });
        }
    }
    // For reviewing a search: the search box has no accessible role yet.
    if (const qsizetype at = QCoreApplication::arguments().indexOf(QStringLiteral("--search"));
        at >= 0 && at + 1 < QCoreApplication::arguments().size()) {
        // Once the start page has settled.
        QTimer::singleShot(2000, &app, [&root, query = QCoreApplication::arguments().at(at + 1)]() {
            root.showSearchForReview(query);
        });
    }
#endif

    // Used by automated checks: prove the window loads, then leave.
    if (QCoreApplication::arguments().contains(QStringLiteral("--smoke-test"))) {
        QTimer::singleShot(1500, &app, &QCoreApplication::quit);
    } else if (!lmp::core::AppPaths::developerDataRoot()) {
        // Copies for checks leave the user's Start menu alone.
        [[maybe_unused]] const QFuture<void> written = QtConcurrent::run([]() {
            lmp::platform::windows::WindowsStartMenuEntry::ensure(lmp::core::AppIdentity::displayName(),
                                                                  lmp::core::AppIdentity::appUserModelId());
        });
    }

    return QGuiApplication::exec();
}

} // namespace
