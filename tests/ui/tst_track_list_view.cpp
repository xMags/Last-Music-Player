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
    void aRowCanBeCarriedFarDownTheList();
};

void TrackListViewTest::aRowCanBeCarriedFarDownTheList()
{
    lmp::ui::MotionEffects effects;
    lmp::ui::AppRoot app(lmp::ui::AppRoot::Parts{.effects = &effects});
    lmp::ui::AppRoot::registerInstance(&app);
    lmp::ui::TrackListModel model;
    model.setTracks(songs());

    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(ListQml, QUrl(QStringLiteral("qrc:/test/Window.qml")));
    const std::unique_ptr<QObject> window(
        component.createWithInitialProperties({{QStringLiteral("songs"), QVariant::fromValue(&model)}}));
    QVERIFY2(window, qPrintable(component.errorString()));
    auto* quickWindow = qobject_cast<QQuickWindow*>(window.get());
    QVERIFY(QTest::qWaitForWindowExposed(quickWindow));
    auto* list = window->property("list").value<QQuickItem*>();
    QVERIFY(list != nullptr);
    auto* view = list->property("view").value<QQuickItem*>();
    QVERIFY(view != nullptr);
    QTRY_COMPARE(view->property("count").toInt(), SongCount);
    QTest::qWait(300);

    QSignalSpy moves(list, SIGNAL(moveRequested(int, int)));
    const QPoint nearBottom(200, quickWindow->height() - 10);
    QTest::mousePress(quickWindow, Qt::LeftButton, Qt::NoModifier, QPoint(200, 70));
    QTest::mouseMove(quickWindow, QPoint(200, 120));
    QTest::mouseMove(quickWindow, QPoint(200, 300));
    QTest::mouseMove(quickWindow, nearBottom);
    QCOMPARE(list->property("dragFrom").toInt(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(view->property("contentY").toReal() > FarDown, 15000);

    // Still in the hand, and in sight.
    QCOMPARE(moves.count(), 0);
    QCOMPARE(list->property("dragFrom").toInt(), 0);
    QQuickItem* carriedRow = nullptr;
    QVERIFY(QMetaObject::invokeMethod(view, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, carriedRow), Q_ARG(int, 0)));
    QVERIFY(carriedRow != nullptr);
    QVERIFY(carriedRow->isVisible());

    const int target = list->property("dragTarget").toInt();
    QTest::mouseRelease(quickWindow, Qt::LeftButton, Qt::NoModifier, nearBottom);
    QTRY_COMPARE(moves.count(), 1);
    QCOMPARE(moves.first().at(0).toInt(), 0);
    QCOMPARE(moves.first().at(1).toInt(), target);
}

QTEST_MAIN(TrackListViewTest)
#include "tst_track_list_view.moc"
