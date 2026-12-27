#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// A grid taller than its page, with its scroll bar in the page's own lane.
constexpr char PageQml[] = R"(
import QtQuick
import LastMusicPlayer

Item {
    id: page

    property bool showsCards: true

    width: 600
    height: 400

    CardGrid {
        anchors.fill: parent
        visible: page.showsCards
        scrollBarHost: page
        model: 40
        delegate: Item {}
    }
}
)";

} // namespace

// The grid of cards that scrolls itself.
class CardGridTest : public QObject {
    Q_OBJECT

private slots:
    void itsScrollBarHidesWithIt()
    {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(PageQml, QUrl());
        const std::unique_ptr<QObject> created(component.create());
        QVERIFY2(created, qPrintable(component.errorString()));
        auto* page = qobject_cast<QQuickItem*>(created.get());
        QVERIFY(page != nullptr);

        const QQuickItem* scrollBar = scrollBarIn(*page);
        QVERIFY(scrollBar != nullptr);
        QTRY_VERIFY(scrollBar->isVisible());

        page->setProperty("showsCards", false);
        QVERIFY(!scrollBar->isVisible());

        page->setProperty("showsCards", true);
        QVERIFY(scrollBar->isVisible());
    }

private:
    [[nodiscard]] static const QQuickItem* scrollBarIn(const QQuickItem& page)
    {
        for (const QQuickItem* item : page.childItems()) {
            if (item->property("laneTopMargin").isValid()) {
                return item;
            }
        }
        return nullptr;
    }
};

QTEST_MAIN(CardGridTest)
#include "tst_card_grid.moc"
