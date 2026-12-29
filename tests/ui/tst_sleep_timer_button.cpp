#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "../core/PlayerFixture.h"
#include "ui/motion/MotionEffects.h"
#include "ui/player/PlayerBarViewModel.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char Controls[] = R"(
import QtQuick
import LastMusicPlayer

Window {
    width: 540
    height: 440
    visible: true
    color: Theme.surface
    Rectangle {
        width: parent.width
        height: 76
        color: "#252931"
        SleepTimerButton {
            objectName: "full"
            anchors.centerIn: parent
            fullScreen: true
        }
    }
    Row {
        x: 130
        y: 375
        spacing: 8
        SleepTimerButton { objectName: "bar" }
        IconButton { iconName: "radio-set" }
        IconButton { iconName: "solid-devices"; iconSize: 18 }
        IconButton { iconName: "fullscreen" }
        IconButton { iconName: "volume" }
    }
}
)";

void click(QQuickWindow& window, const QQuickItem& button)
{
    const auto centre = button.mapToScene(button.boundingRect().center());
    QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, centre.toPoint());
}

} // namespace

class SleepTimerButtonTest : public QObject {
    Q_OBJECT

private slots:
    void bothButtonsControlTheSameTimer();
};

void SleepTimerButtonTest::bothButtonsControlTheSameTimer()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    lmp::ui::PlayerBarViewModel bar(*player);
    lmp::ui::MotionEffects effects;
    lmp::ui::AppRoot app({.playerBar = &bar, .effects = &effects});
    lmp::ui::AppRoot::registerInstance(&app);
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(Controls, QUrl());
    std::unique_ptr<QQuickWindow> window(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    auto* bottom = window->findChild<QQuickItem*>(QStringLiteral("bar"));
    auto* full = window->findChild<QQuickItem*>(QStringLiteral("full"));
    QVERIFY(bottom);
    QVERIFY(full);
    QCOMPARE(bottom->width(), 32);
    QCOMPARE(full->width(), 46);

    click(*window, *bottom);
    QTRY_COMPARE(bar.sleepTimer()->menu()->count(), 5);
    QTest::keyClick(window.get(), Qt::Key_Home);
    QTest::keyClick(window.get(), Qt::Key_Down);
    QTest::keyClick(window.get(), Qt::Key_Return);
    QTRY_COMPARE(bar.sleepTimer()->remaining(), QStringLiteral("30:00"));
    QTRY_VERIFY(bottom->width() > 32);
    QTRY_VERIFY(full->width() > 46);
    fixture.clock.advance(1000);
    QCOMPARE(bar.sleepTimer()->remaining(), QStringLiteral("29:59"));

    click(*window, *bottom);
    QTRY_COMPARE(bar.sleepTimer()->menu()->count(), 6);
    QTest::keyClick(window.get(), Qt::Key_Escape);
    QVERIFY(bar.sleepTimer()->active());
    bottom->setProperty("compact", true);
    QTRY_COMPARE(bottom->width(), 32);
    QVERIFY(full->width() > 46);
    click(*window, *full);
    QTRY_COMPARE(bar.sleepTimer()->menu()->count(), 6);
    QTest::keyClick(window.get(), Qt::Key_End);
    QTest::keyClick(window.get(), Qt::Key_Return);
    QTRY_VERIFY(!bar.sleepTimer()->active());
    QTRY_COMPARE(full->width(), 46);
}

QTEST_MAIN(SleepTimerButtonTest)
#include "tst_sleep_timer_button.moc"
