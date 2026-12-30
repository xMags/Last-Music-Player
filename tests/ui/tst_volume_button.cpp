#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QWheelEvent>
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
    width: 400
    height: 240
    visible: true
    color: Theme.surface
    VolumeButton { objectName: "speaker"; x: 340; y: 190 }
}
)";

QPointF centreOf(const QQuickItem& item)
{
    return item.mapToScene(item.boundingRect().center());
}

void click(QQuickWindow& window, const QQuickItem& item)
{
    // A popup that just opened takes clicks once a frame is drawn.
    window.grabWindow();
    QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, centreOf(item).toPoint());
}

void turnWheel(QQuickWindow& window, const QQuickItem& item, int angle)
{
    const QPointF position = centreOf(item);
    QWheelEvent event(position, window.mapToGlobal(position), {}, QPoint(0, angle), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&window, &event);
}

} // namespace

class VolumeButtonTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theWheelChangesTheVolume();
    void smallTurnsAddUp();
    void thePopupMutesAndTurnsUpFully();

private:
    [[nodiscard]] QQuickItem* buttonIn(const QString& label) const;
    [[nodiscard]] QString speakerIcon() const { return m_speaker->property("iconName").toString(); }

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<lmp::core::PlayerController> m_player;
    std::unique_ptr<lmp::ui::PlayerBarViewModel> m_bar;
    std::unique_ptr<lmp::ui::MotionEffects> m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    QPointer<QQuickItem> m_speaker;
};

void VolumeButtonTest::init()
{
    m_fixture = std::make_unique<PlayerFixture>();
    QVERIFY(m_fixture->ok());
    m_player = m_fixture->makeController();
    m_player->setVolume(0.5);
    m_bar = std::make_unique<lmp::ui::PlayerBarViewModel>(*m_player);
    m_effects = std::make_unique<lmp::ui::MotionEffects>();
    m_app = std::make_unique<lmp::ui::AppRoot>(
        lmp::ui::AppRoot::Parts{.playerBar = m_bar.get(), .effects = m_effects.get()});
    lmp::ui::AppRoot::registerInstance(m_app.get());

    m_engine = std::make_unique<QQmlEngine>();
    QQmlComponent component(m_engine.get());
    component.setData(Controls, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    m_speaker = m_window->findChild<QQuickItem*>(QStringLiteral("speaker"));
    QVERIFY(m_speaker);
}

void VolumeButtonTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_effects.reset();
    m_bar.reset();
    m_player.reset();
    m_fixture.reset();
}

QQuickItem* VolumeButtonTest::buttonIn(const QString& label) const
{
    const QList<QQuickItem*> items = m_speaker->findChildren<QQuickItem*>();
    for (QQuickItem* item : items) {
        if (item->property("label").toString() == label) {
            return item;
        }
    }
    return nullptr;
}

void VolumeButtonTest::theWheelChangesTheVolume()
{
    QCOMPARE(speakerIcon(), QStringLiteral("player-volume-half"));
    turnWheel(*m_window, *m_speaker, 120);
    QCOMPARE(m_bar->volume(), 55);
    for (int turn = 0; turn < 12; ++turn) {
        turnWheel(*m_window, *m_speaker, -120);
    }
    QCOMPARE(m_bar->volume(), 0);
    QCOMPARE(speakerIcon(), QStringLiteral("player-volume-mute"));
}

void VolumeButtonTest::smallTurnsAddUp()
{
    for (int turn = 0; turn < 12; ++turn) {
        turnWheel(*m_window, *m_speaker, 10);
    }
    QVERIFY2(m_bar->volume() >= 54, qPrintable(QString::number(m_bar->volume())));
}

void VolumeButtonTest::thePopupMutesAndTurnsUpFully()
{
    click(*m_window, *m_speaker);
    QTRY_VERIFY(m_speaker->property("opened").toBool());
    QQuickItem* mute = buttonIn(QStringLiteral("Mute"));
    QVERIFY(mute);
    QVERIFY(QTest::qWaitFor([mute]() { return mute->isVisible(); }));
    // Kept inside the window, above the speaker.
    QVERIFY(centreOf(*mute).y() < centreOf(*m_speaker).y());

    click(*m_window, *mute);
    QVERIFY(m_player->muted());
    QCOMPARE(speakerIcon(), QStringLiteral("player-volume-mute"));

    // The wheel brings the volume back where it was, over the popup too.
    turnWheel(*m_window, *mute, 120);
    QVERIFY(!m_player->muted());
    QCOMPARE(m_bar->volume(), 50);

    QQuickItem* full = buttonIn(QStringLiteral("Full volume"));
    QVERIFY(full);
    click(*m_window, *full);
    QCOMPARE(m_bar->volume(), 100);
    QCOMPARE(speakerIcon(), QStringLiteral("player-volume"));

    click(*m_window, *m_speaker);
    QTRY_VERIFY(!m_speaker->property("opened").toBool());
}

QTEST_MAIN(VolumeButtonTest)
#include "tst_volume_button.moc"
