#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"

#include <QGuiApplication>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

// The player bar's quality badge with its dialog, and the Audio quality row
// of Settings.
class AudioQualityUiTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void theDialogLeadsToSettings();
    void theChoiceFollowsTheSetting();
    void theRowShowsOnlyWhatApplies();

private:
    [[nodiscard]] QQuickItem* item(const char* name) const;

    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QObject> m_scene;
};

void AudioQualityUiTest::init()
{
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
    m_engine = std::make_unique<QQmlEngine>();
    m_window = std::make_unique<QQuickWindow>();
    m_window->resize(640, 480);
    QQmlComponent component(m_engine.get());
    component.setData(R"(
import QtQuick
import LastMusicPlayer
Item {
    id: scene

    property int settingsOpened: 0

    width: 640
    height: 480

    QualityBadge {
        id: badge

        objectName: "badge"
        x: 270
        y: 440
        text: "Lossless"
        detail: "16-bit · 44.1 kHz · ALAC"
        meaning: "As good as a CD."
        onSettingsRequested: scene.settingsOpened += 1
    }

    SettingsQualityRow {
        objectName: "row"
        width: 600
        canChoose: true
        dataSaver: false
        quality: badge.text
        format: badge.detail
        onDataSaverRequested: value => dataSaver = value
    }
}
)", QUrl());
    m_scene.reset(component.create());
    QVERIFY2(m_scene, qPrintable(component.errorString()));
    auto* root = qobject_cast<QQuickItem*>(m_scene.get());
    QVERIFY(root != nullptr);
    root->setParentItem(m_window->contentItem());
}

void AudioQualityUiTest::cleanup()
{
    m_scene.reset();
    m_window.reset();
    m_engine.reset();
}

QQuickItem* AudioQualityUiTest::item(const char* name) const
{
    return m_scene->findChild<QQuickItem*>(QLatin1StringView(name));
}

void AudioQualityUiTest::theDialogLeadsToSettings()
{
    QQuickItem* badge = item("badge");
    QVERIFY(badge != nullptr);
    badge->forceActiveFocus();
    QTest::keyClick(m_window.get(), Qt::Key_Space);

    QQuickItem* button = item("openAudioQuality");
    QVERIFY(button != nullptr);
    QTRY_VERIFY(button->isVisible());
    QVERIFY(QMetaObject::invokeMethod(button, "click"));
    QCOMPARE(m_scene->property("settingsOpened").toInt(), 1);
    QTRY_VERIFY(!button->isVisible());
}

void AudioQualityUiTest::theChoiceFollowsTheSetting()
{
    QQuickItem* row = item("row");
    QVERIFY(row != nullptr);
    QCOMPARE(row->property("currentIndex").toInt(), 0);

    QVERIFY(QMetaObject::invokeMethod(row, "activated", Q_ARG(int, 1)));
    QVERIFY(row->property("dataSaver").toBool());
    QCOMPARE(row->property("currentIndex").toInt(), 1);

    // Changed on another device.
    row->setProperty("dataSaver", false);
    QCOMPARE(row->property("currentIndex").toInt(), 0);
}

void AudioQualityUiTest::theRowShowsOnlyWhatApplies()
{
    QQuickItem* row = item("row");
    QQuickItem* badge = item("badge");
    QVERIFY(row != nullptr && badge != nullptr);
    QCOMPARE(row->property("description").toString(), QStringLiteral("Now playing: Lossless · 16-bit 44.1 kHz ALAC"));

    // Nothing lossless playing.
    badge->setProperty("text", QString());
    QCOMPARE(row->property("description").toString(), QString());
    QVERIFY(row->property("selectShown").toBool());

    // A source with one quality says so instead of offering a choice.
    row->setProperty("canChoose", false);
    QVERIFY(!row->property("selectShown").toBool());
    QVERIFY(!row->property("description").toString().isEmpty());
}

QTEST_MAIN(AudioQualityUiTest)
#include "tst_audio_quality_ui.moc"
