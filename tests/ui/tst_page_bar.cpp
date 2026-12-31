#include <QGuiApplication>
#include <QPointF>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QWheelEvent>
#include <QtQml/qqmlextensionplugin.h>

#include <algorithm>
#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// A page with its own title, buttons and heading, one without, and the bar over both.
constexpr char PageQml[] = R"(
import QtQuick
import LastMusicPlayer

Item {
    id: host

    property bool deepPageOpen: true
    property bool hasSongs: true
    property bool hasBack: true
    property bool backStays: false
    property int backs: 0
    property int plays: 0
    property int clicksBehind: 0
    property var controls: []

    width: 800
    height: 400

    PageBar {
        objectName: "bar"
        z: 1
        width: parent.width
        backdrop: scroller
        onControlsMoved: places => host.controls = places
    }

    Flickable {
        id: scroller

        objectName: "scroller"
        anchors.fill: parent
        contentHeight: 2000

        WheelScroll { flickable: scroller }

        MouseArea {
            width: 800
            height: 2000
            onClicked: host.clicksBehind++
        }

        Item {
            id: back

            y: 20
        }

        Loader {
            y: 300
            active: host.deepPageOpen
            sourceComponent: PageHeading {
                hasBack: host.backStays
                backLink: host.hasBack ? back : null
                title: "Morning songs"
                canPlay: host.hasSongs
                onBackClicked: host.backs++
                onPlayClicked: host.plays++
            }
        }
    }
}
)";

// Past the page's Back, which lies 20 down, and past its heading, 300 down.
constexpr qreal ScrolledALittle = 40;
constexpr qreal ScrolledPast = 320;

void clickOn(QQuickWindow& window, const QQuickItem& item)
{
    const QPointF centre = item.mapToScene(QPointF(item.width() / 2, item.height() / 2));
    QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, centre.toPoint());
}

} // namespace

// The bar with Back, the title and Play over a page scrolled past its own.
class PageBarTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void comesWithBackOnceThePagesOwnHasLeft();
    void keepsBackOverAPageBehindAnother();
    void hasTheTitleOnceThePagesOwnHasLeft();
    void goesAtOnceWithItsPage();
    void itsButtonsAreThePagesOwn();
    void hasPlayOnlyForAPageWithSongs();
    void keepsClicksButLetsTheWheelScroll();
    void saysWhereItsButtonsAre();
    void leadsBackToTheTop();
    void theUsersScrollingStopsTheWayUp();
    void aPageWithoutBackHasTheBarOnceItsTitleHasLeft();

private:
    [[nodiscard]] QQuickItem* item(const char* name) const { return m_host->findChild<QQuickItem*>(QLatin1StringView(name)); }
    // The button or text of the bar that says `text`.
    [[nodiscard]] QQuickItem* inBar(const char* property, const QString& text) const;
    void scrollTo(qreal offset) { item("scroller")->setProperty("contentY", offset); }

    QQmlEngine m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QQuickItem> m_host;
};

void PageBarTest::init()
{
    m_host.reset();
    m_window = std::make_unique<QQuickWindow>();
    m_window->resize(800, 400);

    QQmlComponent component(&m_engine);
    component.setData(PageQml, QUrl());
    m_host.reset(qobject_cast<QQuickItem*>(component.create()));
    QVERIFY2(m_host, qPrintable(component.errorString()));
    m_host->setParentItem(m_window->contentItem());
}

QQuickItem* PageBarTest::inBar(const char* property, const QString& text) const
{
    QList<QQuickItem*> left{item("bar")};
    while (!left.isEmpty()) {
        QQuickItem* next = left.takeFirst();
        if (next->isVisible() && next->property(property).toString() == text) {
            return next;
        }
        left.append(next->childItems());
    }
    return nullptr;
}

void PageBarTest::comesWithBackOnceThePagesOwnHasLeft()
{
    const QQuickItem* bar = item("bar");
    QVERIFY(!bar->isVisible());

    scrollTo(20);
    QVERIFY(!bar->isVisible());

    scrollTo(ScrolledALittle);
    QTRY_COMPARE(bar->property("arrival").toReal(), 1.0);
    QVERIFY(inBar("label", QStringLiteral("Back")) != nullptr);
    QVERIFY(inBar("text", QStringLiteral("Morning songs")) == nullptr);
    QVERIFY(inBar("text", QStringLiteral("Play")) == nullptr);

    scrollTo(0);
    QTRY_VERIFY(!bar->isVisible());
}

void PageBarTest::keepsBackOverAPageBehindAnother()
{
    m_host->setProperty("hasBack", false);
    m_host->setProperty("backStays", true);

    // Back alone at the page's top, where clicks beside it still reach the page.
    QQuickItem* back = inBar("label", QStringLiteral("Back"));
    QVERIFY(back != nullptr);
    QCOMPARE(item("bar")->property("arrival").toReal(), 0.0);
    QTRY_COMPARE(m_host->property("controls").toList().size(), 1);
    clickOn(*m_window, *back);
    QCOMPARE(m_host->property("backs").toInt(), 1);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, QPoint(500, 20));
    QCOMPARE(m_host->property("clicksBehind").toInt(), 1);

    // It stays where it is while the bar comes under it.
    const QPointF place = back->mapToScene(QPointF());
    scrollTo(ScrolledALittle);
    QTRY_COMPARE(item("bar")->property("arrival").toReal(), 1.0);
    QCOMPARE(back->mapToScene(QPointF()), place);
    clickOn(*m_window, *back);
    QCOMPARE(m_host->property("backs").toInt(), 2);
}

void PageBarTest::hasTheTitleOnceThePagesOwnHasLeft()
{
    scrollTo(ScrolledPast);
    QTRY_VERIFY(inBar("text", QStringLiteral("Morning songs")) != nullptr);
    QVERIFY(inBar("text", QStringLiteral("Play")) != nullptr);

    scrollTo(ScrolledALittle);
    QTRY_VERIFY(inBar("text", QStringLiteral("Morning songs")) == nullptr);
    QVERIFY(item("bar")->isVisible());
}

void PageBarTest::goesAtOnceWithItsPage()
{
    const QQuickItem* bar = item("bar");
    scrollTo(ScrolledPast);
    QTRY_COMPARE(bar->property("arrival").toReal(), 1.0);

    m_host->setProperty("deepPageOpen", false);

    QTRY_VERIFY(!bar->isVisible());
    QCOMPARE(bar->property("arrival").toReal(), 0.0);

    // A page returned to further down has its bar again.
    m_host->setProperty("deepPageOpen", true);
    QTRY_COMPARE(bar->property("arrival").toReal(), 1.0);
}

void PageBarTest::itsButtonsAreThePagesOwn()
{
    scrollTo(ScrolledPast);
    QTRY_COMPARE(item("bar")->property("arrival").toReal(), 1.0);

    QQuickItem* back = inBar("label", QStringLiteral("Back"));
    QVERIFY(back != nullptr);
    clickOn(*m_window, *back);
    QCOMPARE(m_host->property("backs").toInt(), 1);

    QQuickItem* play = inBar("text", QStringLiteral("Play"));
    QVERIFY(play != nullptr);
    clickOn(*m_window, *play);
    QCOMPARE(m_host->property("plays").toInt(), 1);
}

void PageBarTest::hasPlayOnlyForAPageWithSongs()
{
    m_host->setProperty("hasSongs", false);
    scrollTo(ScrolledPast);
    QTRY_COMPARE(item("bar")->property("arrival").toReal(), 1.0);

    QVERIFY(inBar("label", QStringLiteral("Back")) != nullptr);
    QVERIFY(inBar("text", QStringLiteral("Play")) == nullptr);
}

void PageBarTest::keepsClicksButLetsTheWheelScroll()
{
    QQuickItem* scroller = item("scroller");
    scrollTo(ScrolledPast);
    QTRY_COMPARE(item("bar")->property("arrival").toReal(), 1.0);

    const QPointF onTheBar(500, 20);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, onTheBar.toPoint());
    QCOMPARE(m_host->property("clicksBehind").toInt(), 0);

    QWheelEvent wheel(onTheBar, m_window->mapToGlobal(onTheBar), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QGuiApplication::sendEvent(m_window.get(), &wheel);
    QTRY_VERIFY(scroller->property("contentY").toReal() > ScrolledPast);
}

void PageBarTest::saysWhereItsButtonsAre()
{
    const auto places = [this] { return m_host->property("controls").toList(); };
    const auto holds = [&places](const QQuickItem* button) {
        const QRectF there = button->mapRectToScene(QRectF(0, 0, button->width(), button->height()));
        return std::ranges::any_of(places(), [&there](const QVariant& place) { return place.toRectF() == there; });
    };

    // A layout places its items again only in a window that draws.
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));

    // Back alone at first, and the way up.
    scrollTo(ScrolledALittle);
    QTRY_COMPARE(places().size(), 2);
    scrollTo(ScrolledPast);
    QTRY_COMPARE(places().size(), 3);
    QTRY_VERIFY(holds(inBar("label", QStringLiteral("Back"))));
    QTRY_VERIFY(holds(inBar("text", QStringLiteral("Play"))));
    QTRY_VERIFY(holds(inBar("toolTip", QStringLiteral("Back to top"))));

    // They make room for the window's own buttons.
    constexpr int WindowButtons = 138;
    item("bar")->setProperty("reservedEnd", WindowButtons);
    const QQuickItem* up = inBar("toolTip", QStringLiteral("Back to top"));
    QTRY_VERIFY(up->mapToScene(QPointF(up->width(), 0)).x() < item("bar")->width() - WindowButtons);
    QTRY_VERIFY(holds(up));

    scrollTo(0);
    QTRY_VERIFY(places().isEmpty());
}

void PageBarTest::leadsBackToTheTop()
{
    scrollTo(1500);
    QTRY_COMPARE(item("bar")->property("arrival").toReal(), 1.0);

    QQuickItem* up = inBar("toolTip", QStringLiteral("Back to top"));
    QVERIFY(up != nullptr);
    clickOn(*m_window, *up);

    QTRY_COMPARE(item("scroller")->property("contentY").toReal(), 0.0);
    QTRY_VERIFY(!item("bar")->isVisible());
}

void PageBarTest::theUsersScrollingStopsTheWayUp()
{
    scrollTo(700);
    QTRY_COMPARE(item("bar")->property("arrival").toReal(), 1.0);
    clickOn(*m_window, *inBar("toolTip", QStringLiteral("Back to top")));

    scrollTo(900);

    QTest::qWait(500);
    QCOMPARE(item("scroller")->property("contentY").toReal(), 900.0);
}

void PageBarTest::aPageWithoutBackHasTheBarOnceItsTitleHasLeft()
{
    m_host->setProperty("hasBack", false);
    scrollTo(290);
    QVERIFY(!item("bar")->isVisible());

    scrollTo(ScrolledPast);
    QTRY_COMPARE(item("bar")->property("arrival").toReal(), 1.0);
    QVERIFY(inBar("text", QStringLiteral("Morning songs")) != nullptr);
    QVERIFY(inBar("label", QStringLiteral("Back")) == nullptr);
}

QTEST_MAIN(PageBarTest)
#include "tst_page_bar.moc"
