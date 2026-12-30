#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char TopicQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    id: scene
    property string query: ""
    width: 900
    height: 700
    visible: true
    onQueryChanged: SettingsStyle.query = query
    Component.onCompleted: Motion.reduced = true
    Component.onDestruction: SettingsStyle.query = ""

    SettingsGroup {
        objectName: "topic"
        width: 800
        title: "Playback"

        SettingsSection {
            title: "Sound"

            SettingsRow { objectName: "device"; title: "Output device" }
            SettingsRow { objectName: "hidden"; title: "Hidden device"; shown: false }

            SettingsFold {
                objectName: "fold"
                title: "Equalizer"
                onToggled: open = !open

                SettingsRow { objectName: "preset"; title: "Preset"; keywords: "Rock" }
                SettingsRow { objectName: "preamp"; title: "Preamp" }
            }
        }

        SettingsSection {
            SettingsSwitchRow { objectName: "autoplay"; title: "Autoplay" }
        }
    }
}
)";

} // namespace

// Which settings a search leaves on the page, and what a fold hides.
class SettingsSearchTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void aClosedFoldHidesItsRows();
    void aSearchFindsRows_data();
    void aSearchFindsRows();
    void theTopicComesBackAfterASearch();

private:
    [[nodiscard]] QQuickItem* item(const QString& name) const { return m_window->findChild<QQuickItem*>(name); }
    [[nodiscard]] QStringList shown() const;

    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

void SettingsSearchTest::init()
{
    QTest::failOnWarning(QRegularExpression(QStringLiteral("^qrc:|TypeError|ReferenceError")));
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
    m_engine = std::make_unique<QQmlEngine>();
    QQmlComponent component(m_engine.get());
    component.setData(TopicQml, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void SettingsSearchTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
}

QStringList SettingsSearchTest::shown() const
{
    QStringList names;
    for (const char* name : {"device", "hidden", "preset", "preamp", "autoplay"}) {
        if (item(QLatin1StringView(name))->isVisible()) {
            names.append(QLatin1StringView(name));
        }
    }
    return names;
}

void SettingsSearchTest::aClosedFoldHidesItsRows()
{
    QCOMPARE(shown(), QStringList({QStringLiteral("device"), QStringLiteral("autoplay")}));
    const qreal closed = item(QStringLiteral("topic"))->height();

    QVERIFY(QMetaObject::invokeMethod(item(QStringLiteral("fold")), "toggled"));
    QTRY_COMPARE(shown().size(), 4);
    QTRY_VERIFY(item(QStringLiteral("topic"))->height() > closed);

    QVERIFY(QMetaObject::invokeMethod(item(QStringLiteral("fold")), "toggled"));
    QTRY_COMPARE(item(QStringLiteral("topic"))->height(), closed);
}

void SettingsSearchTest::aSearchFindsRows_data()
{
    QTest::addColumn<QString>("query");
    QTest::addColumn<QStringList>("found");
    QTest::newRow("a title") << QStringLiteral(" AUTO ") << QStringList{QStringLiteral("autoplay")};
    QTest::newRow("a hidden row stays hidden") << QStringLiteral("device") << QStringList{QStringLiteral("device")};
    QTest::newRow("inside a closed fold") << QStringLiteral("rock") << QStringList{QStringLiteral("preset")};
    QTest::newRow("a section") << QStringLiteral("sound")
                               << QStringList{QStringLiteral("device"), QStringLiteral("preset"), QStringLiteral("preamp")};
    QTest::newRow("the topic") << QStringLiteral("playback")
                               << QStringList{QStringLiteral("device"), QStringLiteral("preset"),
                                              QStringLiteral("preamp"), QStringLiteral("autoplay")};
}

void SettingsSearchTest::aSearchFindsRows()
{
    QFETCH(QString, query);
    QFETCH(QStringList, found);
    m_window->setProperty("query", query);
    QTRY_COMPARE(shown(), found);
}

void SettingsSearchTest::theTopicComesBackAfterASearch()
{
    QQuickItem* topic = item(QStringLiteral("topic"));
    QTRY_VERIFY(topic->height() > 0);
    const qreal before = topic->height();

    // Nothing found takes no room, so the page can say so.
    m_window->setProperty("query", QStringLiteral("zzz"));
    QTRY_COMPARE(topic->height(), 0);

    m_window->setProperty("query", QString());
    QTRY_COMPARE(topic->height(), before);
}

QTEST_MAIN(SettingsSearchTest)
#include "tst_settings_search.moc"
