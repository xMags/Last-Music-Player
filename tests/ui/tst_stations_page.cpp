#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTest>
#include <QWheelEvent>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "FakeWindowChrome.h"
#include "StationsFixture.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/motion/CoverFlight.h"
#include "ui/motion/MotionEffects.h"
#include "ui/motion/PageCascade.h"
#include "ui/player/PlayerBarViewModel.h"
#include "ui/shell/AppRoot.h"
#include "ui/shell/WindowChromeViewModel.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

using lmp::test::FakeHttpTransport;
using lmp::test::StationsFixture;

namespace {

constexpr char PageQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 900
    height: 800
    visible: true
    PageBar {
        z: 1
        width: parent.width
        backdrop: stations
    }
    StationsPage {
        id: stations

        anchors.fill: parent
    }
    Component.onCompleted: Motion.reduced = true
}
)";

// The page's grid, whose cards come at the very moment that it moves on its own because
// its header has grown.
constexpr char GridQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    property bool placeholders: false
    property alias pending: grid.pending
    property alias scrolled: grid.scrolled

    width: 900
    height: 800
    visible: true
    BroadcastGrid {
        id: grid

        anchors.fill: parent
        pending: true
        model: pending ? 0 : 60
        header: Item {
            width: grid.contentWidth
            height: placeholders && grid.pending ? 1300 : 500
        }
        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight
        }
    }
    Connections {
        target: Array.from(grid.children).find(child => child.contentY !== undefined)

        function onContentYChanged() {
            if (placeholders && grid.offset() > 0)
                grid.pending = false
        }
    }
}
)";

// Stations with rock, jazz, pop and metal, the first of them the most.
QByteArray fourSounds()
{
    QByteArrayList entries;
    int number = 0;
    int count = 24;
    for (const QByteArray sound : {"rock", "jazz", "pop", "metal"}) {
        for (int station = 0; station < count; ++station) {
            const QByteArray id = QByteArray::number(number++);
            entries.append(R"({"id":"st-)" + id + R"(","name":"FM )" + id + R"(","tags":[")" + sound + R"("]})");
        }
        count -= 4;
    }
    return R"({"stations":[)" + entries.join(',') + "]}";
}

// The visible item with this property value.
QQuickItem* findBy(QQuickItem* root, const char* property, const QString& value)
{
    if (!root->isVisible() || root->opacity() == 0) {
        return nullptr;
    }
    if (root->property(property).toString() == value) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findBy(child, property, value)) {
            return found;
        }
    }
    return nullptr;
}

// The visible item made from this QML file.
QQuickItem* findMadeFrom(QQuickItem* root, const QByteArray& file)
{
    if (!root->isVisible()) {
        return nullptr;
    }
    if (QByteArray(root->metaObject()->className()).startsWith(file + "_QMLTYPE")) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findMadeFrom(child, file)) {
            return found;
        }
    }
    return nullptr;
}

QPoint centreOf(const QQuickItem* item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

} // namespace

// The Live radio page as the user works it.
class StationsPageTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void opensAtItsTop();
    void itsTitleStaysBelowTheWindowsButtons();
    void staysAtItsTopWhileItsHeaderGrows();
    void moreStationsComeNearTheEnd();
    void theScrolledPageHasTheSearch();
    void theScrolledPageChangesItsStations();
    void neighboursTuneTheDial();
    void arrowKeysTuneTheDial();
    void draggingTunesTheDial();
    void theDialEndsAtItsSides();
    void aSearchPutsTheDialAway();
    void typingGoesOnWhileAnswersComeIn();
    void aSpaceAtTheEndStaysWhileTyping();
    void choosingACountryEmptiesTheSearch();
    void theSearchKeepsTheCaretAfterTheCardsHadIt();
    void theButtonPlaysTheStop();
    void theHeartSavesAStation();

private:
    void show(const char* qml);
    [[nodiscard]] QQuickItem* find(const char* property, const QString& value)
    {
        return findBy(m_window->contentItem(), property, value);
    }
    [[nodiscard]] QQuickItem* text(const QString& value) { return find("text", value); }
    // Where something stands in the window, from its middle.
    [[nodiscard]] QPoint placeOf(const QString& value) { return centreOf(text(value)); }
    // Puts the caret in the search box and returns the box.
    QQuickItem* openSearch();
    QQuickItem* scrollToBar();
    void type(const QByteArray& letters);
    // The next question for stations gets this answer, once it was asked.
    void answer(const QByteArray& stations);
    void click(const QPoint& at) { QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, at); }

    std::unique_ptr<StationsFixture> m_fixture;
    lmp::test::FakeWindowChrome m_frame;
    std::unique_ptr<lmp::ui::WindowChromeViewModel> m_chrome;
    lmp::ui::MotionEffects m_effects;
    lmp::ui::PageCascade m_cascade;
    lmp::ui::CoverFlight m_flight;
    std::unique_ptr<lmp::ui::PlayerBarViewModel> m_bar;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

void StationsPageTest::init()
{
    // The cards' download mark asks for the downloads, which this page does without here.
    QTest::failOnWarning(QRegularExpression(QStringLiteral(R"(^qrc:(?!\S*/DownloadMark\.qml))")));
    m_fixture = std::make_unique<StationsFixture>();
    m_bar = std::make_unique<lmp::ui::PlayerBarViewModel>(*m_fixture->player);
    m_chrome = std::make_unique<lmp::ui::WindowChromeViewModel>(&m_frame);
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.windowChrome = m_chrome.get(),
                                                                       .navigator = &m_fixture->navigator,
                                                                       .playerBar = m_bar.get(),
                                                                       .stations = &m_fixture->stations,
                                                                       .trackMenu = &m_fixture->menu,
                                                                       .coverFlight = &m_flight,
                                                                       .cascade = &m_cascade,
                                                                       .effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
    m_engine = std::make_unique<QQmlEngine>();
    // The engine takes ownership of the providers.
    m_engine->addImageProvider(QString(lmp::ui::PlaceholderArtImageProvider::ProviderId),
                               std::make_unique<lmp::ui::PlaceholderArtImageProvider>().release());
    m_fixture->navigator.push(lmp::ui::Route(lmp::ui::Route::Kind::Stations));
    show(PageQml);

    // The answer comes once the page shows its placeholders.
    QTest::qWait(50);
    QVERIFY(m_fixture->addons.transport().answer(QString(StationsFixture::Path), FakeHttpTransport::ok(fourSounds())));
    QTRY_COMPARE(m_fixture->stations.stops()->count(), 5);
    QTRY_VERIFY(text(QStringLiteral("Rock")));
}

void StationsPageTest::show(const char* qml)
{
    QQmlComponent component(m_engine.get());
    component.setData(qml, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void StationsPageTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_chrome.reset();
    m_bar.reset();
    m_fixture.reset();
}

void StationsPageTest::opensAtItsTop()
{
    QTRY_VERIFY(placeOf(QStringLiteral("Live radio")).y() < 80);
    // The tuned stop's name is on the button alone, in the middle of the dial.
    QVERIFY(qAbs(placeOf(QStringLiteral("Popular")).x() - m_window->width() / 2) <= 1);
    QVERIFY(placeOf(QStringLiteral("Rock")).x() > m_window->width() / 2);
    QVERIFY(placeOf(QStringLiteral("Jazz")).x() > placeOf(QStringLiteral("Rock")).x());
}

// The stage's colour goes up to the window's top; what it holds makes room.
void StationsPageTest::itsTitleStaysBelowTheWindowsButtons()
{
    constexpr int titleStripHeight = 32;
    QTRY_VERIFY(placeOf(QStringLiteral("Live radio")).y() < 80);
    const int titleBefore = placeOf(QStringLiteral("Live radio")).y();
    const int stopBefore = placeOf(QStringLiteral("Rock")).y();

    m_chrome->setAttached(true);

    QTRY_COMPARE(placeOf(QStringLiteral("Live radio")).y(), titleBefore + titleStripHeight);
    QCOMPARE(placeOf(QStringLiteral("Rock")).y(), stopBefore + titleStripHeight);
}

void StationsPageTest::staysAtItsTopWhileItsHeaderGrows()
{
    show(GridQml);
    QTest::qWait(50);
    m_window->setProperty("placeholders", true);
    QTRY_VERIFY(!m_window->property("pending").toBool());
    // Once all is still: on the way it passes the top anyway.
    QTest::qWait(200);
    QCOMPARE(m_window->property("scrolled").toReal(), 0.0);
}

void StationsPageTest::moreStationsComeNearTheEnd()
{
    // 72 stations, of which the first full rows show.
    const int atFirst = m_fixture->stations.found()->count();
    QVERIFY(atFirst <= 60);
    const QPoint below(m_window->width() / 2, 700);
    for (int turn = 0; turn < 40 && m_fixture->stations.found()->count() == atFirst; ++turn) {
        QWheelEvent wheel(below, m_window->mapToGlobal(below), {}, QPoint(0, -240), Qt::NoButton, Qt::NoModifier,
                          Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(m_window.get(), &wheel);
        QTest::qWait(20);
    }
    QTRY_VERIFY(m_fixture->stations.found()->count() > atFirst);
}

// Scrolls until the title has left and the bar is there.
QQuickItem* StationsPageTest::scrollToBar()
{
    const QPoint below(m_window->width() / 2, 700);
    for (int turn = 0; turn < 6; ++turn) {
        QWheelEvent wheel(below, m_window->mapToGlobal(below), {}, QPoint(0, -240), Qt::NoButton, Qt::NoModifier,
                          Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(m_window.get(), &wheel);
        QTest::qWait(20);
    }
    const auto bar = [this]() { return findMadeFrom(m_window->contentItem(), "StationBarTools"); };
    (void)QTest::qWaitFor([&bar]() { return bar() != nullptr; });
    return bar();
}

void StationsPageTest::theScrolledPageHasTheSearch()
{
    QVERIFY(!findMadeFrom(m_window->contentItem(), "StationBarTools"));
    QQuickItem* bar = scrollToBar();
    QVERIFY(bar);

    click(centreOf(findMadeFrom(bar, "RoundAction")));
    QTRY_VERIFY(!findMadeFrom(m_window->contentItem(), "StationBarTools"));
    type("aka");
    QTRY_COMPARE(m_fixture->stations.name(), QStringLiteral("aka"));
}

void StationsPageTest::theScrolledPageChangesItsStations()
{
    QQuickItem* bar = scrollToBar();
    QVERIFY(bar);
    QQuickItem* kinds = findMadeFrom(bar, "AppSelect");
    QVERIFY(kinds);
    QCOMPARE(kinds->property("displayText").toString(), QStringLiteral("Popular"));

    kinds->forceActiveFocus();
    QTest::keyClick(m_window.get(), Qt::Key_Down);
    QCOMPARE(m_fixture->stations.tuned(), 1);
}

void StationsPageTest::neighboursTuneTheDial()
{
    click(placeOf(QStringLiteral("Rock")) - QPoint(0, 80));
    QTRY_COMPARE(m_fixture->stations.tuned(), 1);
    QTRY_VERIFY(qAbs(placeOf(QStringLiteral("Rock")).x() - m_window->width() / 2) <= 1);
    QCOMPARE(m_fixture->stations.found()->count(), 24);
    // The one just left stands on the other side.
    QVERIFY(placeOf(QStringLiteral("Popular")).x() < m_window->width() / 2);
}

void StationsPageTest::arrowKeysTuneTheDial()
{
    QQuickItem* button = find("text", QStringLiteral("Popular"));
    QVERIFY(button);
    button->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(m_window.get(), Qt::Key_Right);
    QCOMPARE(m_fixture->stations.tuned(), 1);
    QTest::keyClick(m_window.get(), Qt::Key_Right);
    QCOMPARE(m_fixture->stations.tuned(), 2);
    QTest::keyClick(m_window.get(), Qt::Key_Left);
    QCOMPARE(m_fixture->stations.tuned(), 1);
}

void StationsPageTest::draggingTunesTheDial()
{
    const QPoint start(m_window->width() / 2, 200);
    QTest::mousePress(m_window.get(), Qt::LeftButton, Qt::NoModifier, start);
    for (int moved = 20; moved <= 340; moved += 20) {
        QTest::mouseMove(m_window.get(), start - QPoint(moved, 0));
    }
    // Under the hand the list waits.
    QCOMPARE(m_fixture->stations.tuned(), 0);
    QTest::mouseRelease(m_window.get(), Qt::LeftButton, Qt::NoModifier, start - QPoint(340, 0));
    QTRY_COMPARE(m_fixture->stations.tuned(), 2);
    QTRY_VERIFY(qAbs(placeOf(QStringLiteral("Jazz")).x() - m_window->width() / 2) <= 1);
}

void StationsPageTest::theDialEndsAtItsSides()
{
    // Five stops do not fill this width.
    QQuickItem* button = find("text", QStringLiteral("Popular"));
    button->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(m_window.get(), Qt::Key_Left);
    QCOMPARE(m_fixture->stations.tuned(), 0);

    // They do fill this one, and the dial goes round.
    m_window->setWidth(700);
    QTRY_VERIFY(text(QStringLiteral("Metal")));
    QTest::keyClick(m_window.get(), Qt::Key_Left);
    QCOMPARE(m_fixture->stations.tuned(), 4);
}

void StationsPageTest::aSearchPutsTheDialAway()
{
    m_fixture->answerWith(FakeHttpTransport::ok(R"({"stations":[{"id":"st-9","name":"Akash Radio"}]})"));
    m_fixture->stations.find(QStringLiteral("akash"));
    QTRY_VERIFY(text(QStringLiteral("Akash Radio")));
    QTRY_VERIFY(!text(QStringLiteral("Rock")));
    QTRY_VERIFY(placeOf(QStringLiteral("Akash Radio")).y() < 400);

    m_fixture->answerWith(FakeHttpTransport::ok(fourSounds()));
    m_fixture->stations.find({});
    QTRY_VERIFY(text(QStringLiteral("Rock")));
    QTRY_VERIFY(placeOf(QStringLiteral("Live radio")).y() < 80);
}

QQuickItem* StationsPageTest::openSearch()
{
    QQuickItem* box = findMadeFrom(m_window->contentItem(), "SearchField");
    click(centreOf(box));
    return box;
}

void StationsPageTest::type(const QByteArray& letters)
{
    for (const char letter : letters) {
        QTest::keyClick(m_window.get(), letter);
    }
}

void StationsPageTest::answer(const QByteArray& stations)
{
    FakeHttpTransport& transport = m_fixture->addons.transport();
    const QString path(StationsFixture::Path);
    QTRY_COMPARE(transport.waitingCount(path), 1);
    QVERIFY(transport.answer(path, FakeHttpTransport::ok(stations)));
}

void StationsPageTest::typingGoesOnWhileAnswersComeIn()
{
    const QQuickItem* box = openSearch();
    type("aka");
    QTRY_COMPARE(m_fixture->stations.name(), QStringLiteral("aka"));

    // The next letters are typed before the first ones have their answer.
    type("sh");
    answer(R"({"stations":[{"id":"st-9","name":"Akash Radio"}]})");
    QTRY_COMPARE(m_fixture->stations.found()->count(), 1);
    QCOMPARE(box->property("text").toString(), QStringLiteral("akash"));

    // Nor do the cards take the caret away.
    QTRY_VERIFY(text(QStringLiteral("Akash Radio")));
    type("vani");
    QCOMPARE(box->property("text").toString(), QStringLiteral("akashvani"));
    QTRY_COMPARE(m_fixture->stations.name(), QStringLiteral("akashvani"));
}

void StationsPageTest::aSpaceAtTheEndStaysWhileTyping()
{
    const QQuickItem* box = openSearch();
    type("radio ");
    QTRY_COMPARE(m_fixture->stations.name(), QStringLiteral("radio"));
    type("mirchi");
    QCOMPARE(box->property("text").toString(), QStringLiteral("radio mirchi"));
}

void StationsPageTest::choosingACountryEmptiesTheSearch()
{
    const QQuickItem* box = openSearch();
    type("aka");
    QTRY_COMPARE(m_fixture->stations.name(), QStringLiteral("aka"));
    m_fixture->stations.chooseCountry(QStringLiteral("fr"));
    QCOMPARE(box->property("text").toString(), QString());
}

void StationsPageTest::theSearchKeepsTheCaretAfterTheCardsHadIt()
{
    openSearch();
    type("aka");
    answer(R"({"stations":[{"id":"st-9","name":"Akash Radio"}]})");
    QTRY_VERIFY(text(QStringLiteral("Akash Radio")));
    QTest::keyClick(m_window.get(), Qt::Key_Down);

    const QQuickItem* box = openSearch();
    type("sh");
    answer(R"({"stations":[{"id":"st-8","name":"Akash FM"}]})");
    QTRY_VERIFY(text(QStringLiteral("Akash FM")));
    type("vani");
    QCOMPARE(box->property("text").toString(), QStringLiteral("akashvani"));
}

void StationsPageTest::theButtonPlaysTheStop()
{
    const QQuickItem* button = findMadeFrom(m_window->contentItem(), "RadioPlayButton");
    QVERIFY(button);
    QCOMPARE(button->property("text").toString(), QStringLiteral("Popular"));
    click(centreOf(button));
    QTRY_VERIFY(m_fixture->player->currentTrack().has_value());
    QCOMPARE(m_fixture->player->currentTrack()->title, m_fixture->stations.found()->trackAt(0).title);
    QTRY_VERIFY(m_fixture->stations.onAir());
}

void StationsPageTest::theHeartSavesAStation()
{
    m_window->setHeight(1100);
    QQuickItem* tile = findMadeFrom(m_window->contentItem(), "StationTile");
    QVERIFY(tile);
    QVERIFY(!findMadeFrom(tile, "IconButton"));

    // The first move brings the pointer into the window.
    QTest::mouseMove(m_window.get(), QPoint(1, 1));
    QTest::mouseMove(m_window.get(), centreOf(tile));
    QTRY_VERIFY(findMadeFrom(tile, "IconButton"));
    const QString name = tile->property("title").toString();
    click(centreOf(findMadeFrom(tile, "IconButton")));
    QTRY_COMPARE(m_fixture->stations.stops()->count(), 6);
    QCOMPARE(m_fixture->saved.stations().first().title, name);
    // It plays nothing.
    QVERIFY(!m_fixture->player->currentTrack().has_value());

    // A saved station's heart stays once the pointer has gone.
    QTest::mouseMove(m_window.get(), QPoint(1, 1));
    QTest::qWait(300);
    QVERIFY(findMadeFrom(tile, "IconButton"));
}

QTEST_MAIN(StationsPageTest)
#include "tst_stations_page.moc"
