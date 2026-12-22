#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

class AudioQualityPageTest : public QObject {
    Q_OBJECT

private slots:
    void badgeOpensSettingsAndBothChoicesWork()
    {
        QQmlEngine engine;
        QQuickWindow window;
        window.resize(640, 480);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import LastMusicPlayer
Item {
    width: 640
    height: 480
    QualityBadge {
        id: badge
        objectName: "badge"
        x: 270
        y: 420
        text: "Lossless"
        detail: "16-bit · 44.1 kHz · ALAC"
        onSettingsRequested: page.visible = true
    }
    AudioQualityPage {
        id: page
        objectName: "quality"
        width: 640
        visible: false
        quality: badge.text
        detail: badge.detail
        canChoose: true
        dataSaver: false
        onSelected: enabled => dataSaver = enabled
        onBack: visible = false
    }
}
)", QUrl());
        std::unique_ptr<QObject> scene(component.create());
        QVERIFY2(scene, qPrintable(component.errorString()));
        auto* root = qobject_cast<QQuickItem*>(scene.get());
        QVERIFY(root);
        root->setParentItem(window.contentItem());
        auto* badge = root->findChild<QQuickItem*>(QStringLiteral("badge"));
        auto* page = root->findChild<QQuickItem*>(QStringLiteral("quality"));
        QVERIFY(badge && page);
        badge->forceActiveFocus();
        QTest::keyClick(&window, Qt::Key_Space);
        auto* action = badge->findChild<QQuickItem*>(QStringLiteral("openQuality"));
        QVERIFY(action);
        QTRY_VERIFY(action->isVisible());
        QVERIFY(QMetaObject::invokeMethod(action, "click"));
        QVERIFY(page->isVisible());

        auto* saver = page->findChild<QQuickItem*>(QStringLiteral("dataSaver"));
        auto* best = page->findChild<QQuickItem*>(QStringLiteral("bestAvailable"));
        QVERIFY(saver && best);
        QVERIFY(best->property("checked").toBool());
        QVERIFY(QMetaObject::invokeMethod(saver, "click"));
        QVERIFY(page->property("dataSaver").toBool());
        QVERIFY(saver->property("checked").toBool());
        QVERIFY(!best->property("checked").toBool());
        QVERIFY(QMetaObject::invokeMethod(best, "click"));
        QVERIFY(!page->property("dataSaver").toBool());
        page->setProperty("canChoose", false);
        QVERIFY(!saver->isVisible());
        QVERIFY(!best->isVisible());
    }
};

QTEST_MAIN(AudioQualityPageTest)
#include "tst_audio_quality_page.moc"
