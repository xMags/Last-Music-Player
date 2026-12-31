#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "core/model/Track.h"
#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"
#include "ui/tracks/TrackListModel.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr int SongCount = 80;
// Well past the rows a list keeps outside its view.
constexpr qreal FarDown = 1600;

constexpr char ListQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 700
    height: 700
    visible: true
    required property TrackListModel songs
    property alias list: list
    TrackListView { id: list; anchors.fill: parent; model: songs; reorderable: true }
}
)";

QList<lmp::core::Track> songs()
{
    QList<lmp::core::Track> tracks;
    for (int number = 0; number < SongCount; ++number) {
        lmp::core::Track track;
        track.title = QStringLiteral("Song %1").arg(number);
        track.filePath = QStringLiteral("C:/songs/%1.mp3").arg(number);
        tracks.append(track);
    }
    return tracks;
}

} // namespace

// The rows of a song page in a window.
class TrackListViewTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aRowCanBeCarriedFarDownTheList();
    void aListThatChangesEndsTheDrag();

private:
    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<lmp::ui::TrackListModel> m_model;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    QQuickItem* m_list = nullptr;
    QQuickItem* m_view = nullptr;
};

void TrackListViewTest::init()
{
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
    m_model = std::make_unique<lmp::ui::TrackListModel>();
    m_model->setTracks(songs());

    m_engine = std::make_unique<QQmlEngine>();
    QQmlComponent component(m_engine.get());
    component.setData(ListQml, QUrl(QStringLiteral("qrc:/test/Window.qml")));
    m_window.reset(qobject_cast<QQuickWindow*>(
        component.createWithInitialProperties({{QStringLiteral("songs"), QVariant::fromValue(m_model.get())}})));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    m_list = m_window->property("list").value<QQuickItem*>();
    QVERIFY(m_list != nullptr);
    m_view = m_list->property("view").value<QQuickItem*>();
    QVERIFY(m_view != nullptr);
    QTRY_COMPARE(m_view->property("count").toInt(), SongCount);
    QTest::qWait(300);
}

void TrackListViewTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_model.reset();
    m_app.reset();
}

void TrackListViewTest::aRowCanBeCarriedFarDownTheList()
{
    QSignalSpy moves(m_list, SIGNAL(moveRequested(int, int)));
    const QPoint nearBottom(200, m_window->height() - 10);
    QTest::mousePress(m_window.get(), Qt::LeftButton, Qt::NoModifier, QPoint(200, 70));
    QTest::mouseMove(m_window.get(), QPoint(200, 120));
    QTest::mouseMove(m_window.get(), QPoint(200, 300));
    QTest::mouseMove(m_window.get(), nearBottom);
    QCOMPARE(m_list->property("dragFrom").toInt(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(m_view->property("contentY").toReal() > FarDown, 15000);

    // Still in the hand, and in sight.
    QCOMPARE(moves.count(), 0);
    QCOMPARE(m_list->property("dragFrom").toInt(), 0);
    QQuickItem* carriedRow = nullptr;
    QVERIFY(QMetaObject::invokeMethod(m_view, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, carriedRow), Q_ARG(int, 0)));
    QVERIFY(carriedRow != nullptr);
    QVERIFY(carriedRow->isVisible());

    const int target = m_list->property("dragTarget").toInt();
    QTest::mouseRelease(m_window.get(), Qt::LeftButton, Qt::NoModifier, nearBottom);
    QTRY_COMPARE(moves.count(), 1);
    QCOMPARE(moves.first().at(0).toInt(), 0);
    QCOMPARE(moves.first().at(1).toInt(), target);
}

void TrackListViewTest::aListThatChangesEndsTheDrag()
{
    QSignalSpy moves(m_list, SIGNAL(moveRequested(int, int)));
    const QPoint start(200, 200);
    const QPoint end(200, 400);
    QTest::mousePress(m_window.get(), Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(m_window.get(), QPoint(200, 260));
    QTest::mouseMove(m_window.get(), end);
    QVERIFY(m_list->property("dragFrom").toInt() > 0);

    // Another device removed the first song: every row number now means another song.
    m_model->setTracks(songs().sliced(1));
    QTRY_COMPARE(m_view->property("count").toInt(), SongCount - 1);
    QCOMPARE(m_list->property("dragFrom").toInt(), -1);

    QTest::mouseRelease(m_window.get(), Qt::LeftButton, Qt::NoModifier, end);
    QTest::qWait(50);
    QCOMPARE(moves.count(), 0);
}

QTEST_MAIN(TrackListViewTest)
#include "tst_track_list_view.moc"
