#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "../core/PlayerFixture.h"
#include "ui/motion/MotionEffects.h"
#include "ui/player/QueueListModel.h"
#include "ui/player/QueueRailViewModel.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// The focus moves only once a row that left has faded out.
constexpr int RowsLeaveMs = 600;

// Songs up next, and a place well past the rows a list keeps outside its view.
constexpr int LongQueue = 80;
constexpr qreal FarDown = 1600;

constexpr char ListQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 400
    height: 700
    visible: true
    property alias list: list
    QueueList { id: list; anchors.fill: parent }
}
)";

QQuickItem* findOfClass(QQuickItem* root, const char* className)
{
    if (root->inherits(className)) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findOfClass(child, className)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace

// The Up Next list in a window.
class QueueListTest : public QObject {
    Q_OBJECT

private slots:
    void noRowTakesFocusWhenTheQueueChanges();
    void aRowCanBeCarriedFarDownTheQueue();
};

void QueueListTest::noRowTakesFocusWhenTheQueueChanges()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    const std::unique_ptr<lmp::core::PlayerController> player = fixture.makeController();
    lmp::ui::QueueRailViewModel rail(*player);
    lmp::ui::MotionEffects effects;
    lmp::ui::AppRoot app(lmp::ui::AppRoot::Parts{.queueRail = &rail, .effects = &effects});
    lmp::ui::AppRoot::registerInstance(&app);

    const QStringList names{QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three"),
                            QStringLiteral("four")};
    player->playInContext(fixture.song(names.first()), fixture.songs(names));
    settle();
    fixture.audio.start();

    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(ListQml, QUrl(QStringLiteral("qrc:/test/Window.qml")));
    const std::unique_ptr<QObject> window(component.create());
    QVERIFY2(window, qPrintable(component.errorString()));
    auto* quickWindow = qobject_cast<QQuickWindow*>(window.get());
    QVERIFY(QTest::qWaitForWindowExposed(quickWindow));
    auto* list = findOfClass(quickWindow->contentItem(), "QQuickListView");
    QVERIFY(list != nullptr);
    QTRY_COMPARE(list->property("count").toInt(), 3);

    // The second row's "..." was pressed, and the row then left the queue.
    QQuickItem* row = nullptr;
    QVERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, row), Q_ARG(int, 1)));
    QVERIFY(row != nullptr);
    auto* more = findOfClass(row, "QQuickAbstractButton");
    QVERIFY(more != nullptr);
    more->forceActiveFocus(Qt::MouseFocusReason);
    rail.removeRow(1, rail.queue()->keyAt(1));
    QTRY_COMPARE(list->property("count").toInt(), 2);
    QTRY_COMPARE(quickWindow->activeFocusItem(), list);
    QTest::qWait(RowsLeaveMs);

    player->next();
    QTRY_COMPARE(list->property("count").toInt(), 1);
    QTest::qWait(RowsLeaveMs);
    QCOMPARE(quickWindow->activeFocusItem(), list);
}

void QueueListTest::aRowCanBeCarriedFarDownTheQueue()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    const std::unique_ptr<lmp::core::PlayerController> player = fixture.makeController();
    lmp::ui::QueueRailViewModel rail(*player);
    lmp::ui::MotionEffects effects;
    lmp::ui::AppRoot app(lmp::ui::AppRoot::Parts{.queueRail = &rail, .effects = &effects});
    lmp::ui::AppRoot::registerInstance(&app);

    QStringList names;
    for (int number = 0; number <= LongQueue; ++number) {
        names.append(QStringLiteral("song%1").arg(number));
    }
    player->playInContext(fixture.song(names.first()), fixture.songs(names));
    settle();
    fixture.audio.start();

    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(ListQml, QUrl(QStringLiteral("qrc:/test/Window.qml")));
    const std::unique_ptr<QObject> window(component.create());
    QVERIFY2(window, qPrintable(component.errorString()));
    auto* quickWindow = qobject_cast<QQuickWindow*>(window.get());
    QVERIFY(QTest::qWaitForWindowExposed(quickWindow));
    auto* list = findOfClass(quickWindow->contentItem(), "QQuickListView");
    QVERIFY(list != nullptr);
    QTRY_COMPARE(list->property("count").toInt(), LongQueue);
    QTest::qWait(RowsLeaveMs);

    const QString carriedKey = rail.queue()->keyAt(0);
    const QPoint grip(150, 28);
    const QPoint nearBottom(150, quickWindow->height() - 10);
    QTest::mousePress(quickWindow, Qt::LeftButton, Qt::NoModifier, grip);
    QTest::mouseMove(quickWindow, QPoint(150, 300));
    QTest::mouseMove(quickWindow, nearBottom);
    QTRY_VERIFY_WITH_TIMEOUT(list->property("contentY").toReal() > FarDown, 15000);
    QTest::mouseRelease(quickWindow, Qt::LeftButton, Qt::NoModifier, nearBottom);

    // It landed where it was let go, and the list came to rest.
    QTRY_VERIFY(rail.queue()->keyAt(0) != carriedKey);
    const qreal restingPlace = list->property("contentY").toReal();
    QTest::qWait(300);
    QVERIFY(qAbs(list->property("contentY").toReal() - restingPlace) < 60);
}

QTEST_MAIN(QueueListTest)
#include "tst_queue_list.moc"
