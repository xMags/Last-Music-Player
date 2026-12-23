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

// The player bar's quality badge with its panel, and the Audio Quality card
// of Settings.
class AudioQualityUiTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void thePanelLeadsToSettings();
    void theChoiceFollowsTheSetting();
    void theCardShowsOnlyWhatApplies();

private:
    [[nodiscard]] QQuickItem* item(const char* name) const;

    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QObject> m_scene;
};

void AudioQualityUiTest::init()
{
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
        onSettingsRequested: scene.settingsOpened += 1
    }

    SettingsQualitySection {
        objectName: "card"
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

void AudioQualityUiTest::thePanelLeadsToSettings()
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
    QQuickItem* card = item("card");
    QQuickItem* best = item("bestAvailable");
    QQuickItem* saver = item("dataSaver");
    QVERIFY(card != nullptr && best != nullptr && saver != nullptr);
    QVERIFY(best->property("picked").toBool());

    QVERIFY(QMetaObject::invokeMethod(saver, "click"));
    QVERIFY(card->property("dataSaver").toBool());
    QVERIFY(saver->property("picked").toBool());
    QVERIFY(!best->property("picked").toBool());

    // Changed on another device.
    card->setProperty("dataSaver", false);
    QVERIFY(best->property("picked").toBool());
    QVERIFY(!saver->property("picked").toBool());
}

void AudioQualityUiTest::theCardShowsOnlyWhatApplies()
{
    QQuickItem* card = item("card");
    QQuickItem* badge = item("badge");
    QQuickItem* playing = item("nowPlaying");
    QVERIFY(card != nullptr && badge != nullptr && playing != nullptr);
    QCOMPARE(playing->property("description").toString(), QStringLiteral("Lossless · 16-bit 44.1 kHz ALAC"));
    QVERIFY(playing->isVisible());
    QVERIFY(!item("sourceQuality")->isVisible());

    // A source with one quality says so instead of offering a choice.
    card->setProperty("canChoose", false);
    QVERIFY(!item("bestAvailable")->isVisible());
    QVERIFY(!item("dataSaver")->isVisible());
    QVERIFY(item("sourceQuality")->isVisible());

    // Nothing lossless playing.
    badge->setProperty("text", QString());
    QVERIFY(!playing->isVisible());
    QVERIFY(card->isVisible());
}

QTEST_MAIN(AudioQualityUiTest)
#include "tst_audio_quality_ui.moc"
