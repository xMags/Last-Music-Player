#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char WindowQml[] = R"(
import QtQuick
import QtQuick.Controls
import LastMusicPlayer
ApplicationWindow {
    id: window

    property alias shared: look.shared
    property alias wordCount: button.wordCount
    readonly property color wanted: Theme.surface
    readonly property color shown: shared.background.children[1].color

    width: 800
    height: 600
    visible: true

    Item {
        id: button

        property int wordCount: 1

        x: 400
        y: 300
        width: 40
        height: 40
        ToolTip.visible: true
        ToolTip.text: Array(wordCount).fill("Shuffle").join(" ")
    }

    ToolTipLook {
        id: look
    }
}
)";

} // namespace

// Every tooltip of the app is one shared popup, which wears the app's look.
class ToolTipLookTest : public QObject {
    Q_OBJECT

private slots:
    void dressesTheSharedToolTip()
    {
        const std::unique_ptr<QObject> window = makeWindow();
        QVERIFY(window);
        QObject* toolTip = sharedToolTip(*window);
        QVERIFY(toolTip);

        QTRY_VERIFY(toolTip->property("opened").toBool());
        QCOMPARE(window->property("shown"), window->property("wanted"));
        auto* bubble = toolTip->property("background").value<QQuickItem*>();
        auto* label = toolTip->property("contentItem").value<QQuickItem*>();
        QVERIFY(bubble != nullptr && label != nullptr);
        QVERIFY(bubble->isVisible() && label->isVisible());
        QVERIFY(label->parentItem() != nullptr);
        QCOMPARE(label->parentItem(), bubble->parentItem());
        QCOMPARE(label->childItems().constFirst()->property("text").toString(), QStringLiteral("Shuffle"));
        // Above the button, clear of it.
        QTRY_COMPARE(toolTip->property("y").toReal() + toolTip->property("height").toReal(), -6.0);
    }

    void wrapsLongText()
    {
        const std::unique_ptr<QObject> window = makeWindow();
        QVERIFY(window);
        QObject* toolTip = sharedToolTip(*window);
        QVERIFY(toolTip);
        QTRY_VERIFY(toolTip->property("opened").toBool());
        const qreal oneLine = toolTip->property("height").toReal();

        window->setProperty("wordCount", 40);
        QTRY_COMPARE(toolTip->property("width").toReal(), 340.0);
        QTRY_VERIFY(toolTip->property("height").toReal() > 2 * oneLine);
    }

private:
    [[nodiscard]] static QObject* sharedToolTip(const QObject& window)
    {
        return window.property("shared").value<QObject*>();
    }

    std::unique_ptr<QObject> makeWindow()
    {
        m_engine = std::make_unique<QQmlEngine>();
        QQmlComponent component(m_engine.get());
        component.setData(WindowQml, QUrl());
        std::unique_ptr<QObject> window(component.create());
        if (window == nullptr) {
            qWarning("%s", qPrintable(component.errorString()));
        }
        return window;
    }

    std::unique_ptr<QQmlEngine> m_engine;
};

QTEST_MAIN(ToolTipLookTest)
#include "tst_tool_tip_look.moc"
