#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "ui/menus/MenuItemListModel.h"
#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr int LongMenu = 30;
constexpr int ShortMenu = 3;

constexpr char MenuQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    id: window
    width: 500
    height: 400
    visible: true
    required property MenuItemListModel items
    property alias menu: menu
    property string picked: ""
    ActionMenu { id: menu; items: window.items; onTriggered: itemId => window.picked = itemId }
}
)";

QQuickItem* entryNamed(QQuickItem* root, const QString& label)
{
    if (root->property("label").toString() == label) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = entryNamed(child, label)) {
            return found;
        }
    }
    return nullptr;
}

QString labelOf(int number)
{
    return QStringLiteral("Playlist %1").arg(number);
}

// A menu of `count` entries, open in a small window.
struct OpenMenu {
    explicit OpenMenu(int count)
        : app(lmp::ui::AppRoot::Parts{.effects = &effects})
    {
        lmp::ui::AppRoot::registerInstance(&app);
        for (int number = 1; number <= count; ++number) {
            items.addItem(QString::number(number), labelOf(number));
        }
        QQmlComponent component(&engine);
        component.setData(MenuQml, QUrl(QStringLiteral("qrc:/test/Window.qml")));
        window.reset(qobject_cast<QQuickWindow*>(
            component.createWithInitialProperties({{QStringLiteral("items"), QVariant::fromValue(&items)}})));
    }

    // Opens it and waits until it has settled.
    bool open()
    {
        if (!window || !QTest::qWaitForWindowExposed(window.get())) {
            return false;
        }
        menu = window->property("menu").value<QObject*>();
        return QMetaObject::invokeMethod(menu, "openAt", Q_ARG(QVariant, 20), Q_ARG(QVariant, 20))
            && QTest::qWaitFor([this] { return menu->property("opened").toBool(); });
    }

    // Where an entry is in the window.
    [[nodiscard]] QRectF placeOf(int number) const
    {
        QQuickItem* entry = entryNamed(window->contentItem()->parentItem() ? window->contentItem()->parentItem()
                                                                          : window->contentItem(),
                                       labelOf(number));
        return entry != nullptr ? entry->mapRectToScene(entry->boundingRect()) : QRectF();
    }

    lmp::ui::MotionEffects effects;
    lmp::ui::AppRoot app;
    lmp::ui::MenuItemListModel items;
    QQmlEngine engine;
    std::unique_ptr<QQuickWindow> window;
    QObject* menu = nullptr;
};

} // namespace

// The menu of actions in a window.
class ActionMenuTest : public QObject {
    Q_OBJECT

private slots:
    void aLongMenuStaysInTheWindow();
    void theWheelReachesTheLastEntry();
    void aShortMenuShowsAllOfItself();
};

void ActionMenuTest::aLongMenuStaysInTheWindow()
{
    OpenMenu shown(LongMenu);
    QVERIFY(shown.open());
    const QRectF window(QPointF(), shown.window->size());

    QVERIFY(shown.menu->property("height").toReal() <= window.height());
    QVERIFY(window.contains(shown.placeOf(1)));

    // The keys bring the entry they go to into view.
    QTest::keyClick(shown.window.get(), Qt::Key_End);
    QTRY_VERIFY(window.contains(shown.placeOf(LongMenu)));
    QTest::keyClick(shown.window.get(), Qt::Key_Return);
    QCOMPARE(shown.window->property("picked").toString(), QString::number(LongMenu));
}

void ActionMenuTest::theWheelReachesTheLastEntry()
{
    OpenMenu shown(LongMenu);
    QVERIFY(shown.open());
    const QRectF window(QPointF(), shown.window->size());

    for (int notch = 0; notch < LongMenu; ++notch) {
        QTest::wheelEvent(shown.window.get(), QPointF(100, 200), QPoint(0, -120));
    }
    QTRY_VERIFY(window.contains(shown.placeOf(LongMenu)));
    QTest::qWait(500);
    QTest::mouseClick(shown.window.get(), Qt::LeftButton, Qt::NoModifier,
                      shown.placeOf(LongMenu).center().toPoint());
    QCOMPARE(shown.window->property("picked").toString(), QString::number(LongMenu));
}

void ActionMenuTest::aShortMenuShowsAllOfItself()
{
    OpenMenu shown(ShortMenu);
    QVERIFY(shown.open());

    const QRectF first = shown.placeOf(1);
    const QRectF last = shown.placeOf(ShortMenu);
    QCOMPARE(last.bottom() - first.top(), shown.menu->property("height").toReal() - 8);
}

QTEST_MAIN(ActionMenuTest)
#include "tst_action_menu.moc"
