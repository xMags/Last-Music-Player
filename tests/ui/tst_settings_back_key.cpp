#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "ui/motion/MotionEffects.h"
#include "ui/navigation/Navigator.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char WindowQml[] = R"(
import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer
Window {
    width: 400
    height: 300
    visible: true
    property alias backKey: backKey
    property alias popup: popup
    SettingsBackKey { id: backKey }
    T.Popup { id: popup; width: 100; height: 100; focus: true; closePolicy: T.Popup.CloseOnEscape }
}
)";

} // namespace

// Escape on a topic of Settings.
class SettingsBackKeyTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void escapeGoesUpToTheTopics();
    void anOpenPopupClosesFirst();
    void itRestsWhileBlocked();

private:
    [[nodiscard]] QString topic() const { return m_navigator->current().param(QStringLiteral("topic")); }

    std::unique_ptr<lmp::ui::Navigator> m_navigator;
    std::unique_ptr<lmp::ui::MotionEffects> m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

void SettingsBackKeyTest::init()
{
    m_navigator = std::make_unique<lmp::ui::Navigator>();
    m_effects = std::make_unique<lmp::ui::MotionEffects>();
    m_app = std::make_unique<lmp::ui::AppRoot>(
        lmp::ui::AppRoot::Parts{.navigator = m_navigator.get(), .effects = m_effects.get()});
    lmp::ui::AppRoot::registerInstance(m_app.get());

    m_engine = std::make_unique<QQmlEngine>();
    QQmlComponent component(m_engine.get());
    component.setData(WindowQml, QUrl(QStringLiteral("qrc:/test/Window.qml")));
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));

    m_navigator->openSettings(QStringLiteral("playback"));
    QCOMPARE(topic(), QStringLiteral("playback"));
}

void SettingsBackKeyTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_effects.reset();
    m_navigator.reset();
}

void SettingsBackKeyTest::escapeGoesUpToTheTopics()
{
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(topic(), QString());
}

void SettingsBackKeyTest::anOpenPopupClosesFirst()
{
    auto* popup = m_window->property("popup").value<QObject*>();
    QVERIFY(QMetaObject::invokeMethod(popup, "open"));
    QTRY_VERIFY(popup->property("opened").toBool());

    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QCOMPARE(topic(), QStringLiteral("playback"));

    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(topic(), QString());
}

void SettingsBackKeyTest::itRestsWhileBlocked()
{
    m_window->property("backKey").value<QObject*>()->setProperty("blocked", true);

    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(topic(), QStringLiteral("playback"));
}

QTEST_MAIN(SettingsBackKeyTest)
#include "tst_settings_back_key.moc"
