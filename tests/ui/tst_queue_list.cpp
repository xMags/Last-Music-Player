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
#include "ui/toasts/ToastQueue.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// The focus moves only once a row that left has faded out.
constexpr int RowsLeaveMs = 600;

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
};

void QueueListTest::noRowTakesFocusWhenTheQueueChanges()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    lmp::ui::ToastQueue toasts;
    const std::unique_ptr<lmp::core::PlayerController> player = fixture.makeController();
    lmp::ui::QueueRailViewModel rail(*player, toasts);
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

QTEST_MAIN(QueueListTest)
#include "tst_queue_list.moc"
