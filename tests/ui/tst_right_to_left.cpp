#include <QGuiApplication>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRectF>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <cmath>
#include <memory>
#include <utility>

#include "platform/IWindowChrome.h"
#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"
#include "ui/shell/WindowChromeViewModel.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// Mirrored from its window, as the app is (Main.qml).
constexpr char PartsQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    id: window
    width: 900
    height: 700
    visible: true
    LayoutMirroring.enabled: Direction.mirrored
    LayoutMirroring.childrenInherit: true
    property real placed: Direction.place(20, 100, 900)
    property string line: Direction.parts("Artist · Album · 3:05")
    property string link: Direction.arrowed("See all ›")
    property bool menuMirrored: menu.contentItem.LayoutMirroring.enabled
    property alias chevron: chevron
    property alias down: down
    property alias skip: skip
    property alias slider: slider
    property alias shelf: shelf
    property alias grid: grid
    property alias label: label
    property ActionMenu menu: ActionMenu {
        parent: window.contentItem
        items: MenuItemListModel { id: rows }
        Component.onCompleted: rows.addItem("one", "First", "play", false)
    }
    TitleStrip { width: window.width }
    Icon { id: chevron; name: "chevron" }
    Icon { id: down; name: "chevron"; rotation: 90 }
    Icon { id: skip; name: "skip-fwd" }
    AppText { id: label; y: 20; width: 400; text: "Latin title" }
    AppSlider { id: slider; x: 100; y: 60; width: 200; stepSize: 0.1; sourceValue: 0.2 }
    Shelf {
        id: shelf
        x: 100; y: 100; width: 700
        model: 12
        delegate: Rectangle { required property int index; objectName: "card" + index; width: 156; height: 156 }
    }
    CardGrid {
        id: grid
        x: 100; y: 400; width: 700; height: 280
        model: 9
        delegate: Item {
            id: cell
            required property int index
            width: grid.cellWidth
            height: grid.cellHeight
            Rectangle { anchors.left: parent.left; objectName: "cell" + cell.index; width: grid.cardWidth; height: 100 }
        }
    }
}
)";

// Remembers where the caption buttons are said to be.
class FakeChrome final : public lmp::platform::IWindowChrome {
public:
    bool attach(quintptr) override { return true; }
    void setDarkFrame(bool) override {}
    bool setBackdrop(lmp::platform::WindowBackdrop) override { return false; }
    bool backdropActive() const override { return false; }
    void setDragStripHeight(qreal) override {}
    void setCaptionButtons(const QRectF& minimize, const QRectF& maximize, const QRectF& close) override
    {
        minimizeButton = minimize;
        maximizeButton = maximize;
        closeButton = close;
    }
    void minimize() override {}
    void toggleMaximize() override {}
    void close() override {}
    bool maximized() const override { return false; }
    bool active() const override { return true; }
    bool maximizeHovered() const override { return false; }
    bool maximizePressed() const override { return false; }
    bool moving() const override { return false; }
    void setStateHandler(StateHandler handler) override { m_handler = std::move(handler); }

    QRectF minimizeButton;
    QRectF maximizeButton;
    QRectF closeButton;

private:
    StateHandler m_handler;
};

QQuickItem* findNamed(QQuickItem* root, const QString& name)
{
    if (root->objectName() == name) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findNamed(child, name)) {
            return found;
        }
    }
    return nullptr;
}

QRectF inWindow(const QQuickItem* item)
{
    return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
}

} // namespace

// The shared parts in both directions: with left to right they stand where
// they always did, with right to left they are mirrored.
class RightToLeftTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.windowChrome = &m_chromeModel, .effects = &m_effects});
        lmp::ui::AppRoot::registerInstance(m_app.get());
    }

    void cleanup()
    {
        m_window.reset();
        m_engine.reset();
        m_app.reset();
        QGuiApplication::setLayoutDirection(Qt::LeftToRight);
    }

    void placesAndLines()
    {
        show(Qt::LeftToRight);
        QCOMPARE(m_window->property("placed").toReal(), 20.0);
        QCOMPARE(m_window->property("line").toString(), QStringLiteral("Artist · Album · 3:05"));
        QCOMPARE(m_window->property("link").toString(), QStringLiteral("See all ›"));

        show(Qt::RightToLeft);
        QCOMPARE(m_window->property("placed").toReal(), 780.0);
        QCOMPARE(m_window->property("line").toString(),
                 QStringLiteral("\u200F\u2068Artist\u2069 · \u2068Album\u2069 · \u20683:05\u2069"));
        QCOMPARE(m_window->property("link").toString(), QStringLiteral("\u200FSee all ›"));
    }

    void onlyIconsThatPointAheadTurn()
    {
        show(Qt::LeftToRight);
        QVERIFY(!item("chevron")->property("turned").toBool());

        show(Qt::RightToLeft);
        QVERIFY(item("chevron")->property("turned").toBool());
        QVERIFY(!item("skip")->property("turned").toBool());
    }

    void aChevronPointingDownStillDoes()
    {
        show(Qt::LeftToRight);
        const QPointF tip = chevronTip(item("down"));
        QVERIFY(tip.y() > 0);

        show(Qt::RightToLeft);
        QCOMPARE(chevronTip(item("down")), tip);
        QVERIFY(chevronTip(item("chevron")).x() < 0);
    }

    void latinTextIsAlignedToTheStart()
    {
        show(Qt::LeftToRight);
        QCOMPARE(item("label")->property("effectiveHorizontalAlignment").toInt(), int(Qt::AlignLeft));

        show(Qt::RightToLeft);
        QCOMPARE(item("label")->property("effectiveHorizontalAlignment").toInt(), int(Qt::AlignRight));
    }

    void sliderKeysFollowWhatIsSeen()
    {
        show(Qt::LeftToRight);
        QCOMPARE(valueAfterRightKey(), 0.3);
        QCOMPARE(hoverRatioNearTheLeft(), 0.1);

        show(Qt::RightToLeft);
        QCOMPARE(valueAfterRightKey(), 0.1);
        QCOMPARE(hoverRatioNearTheLeft(), 0.9);
    }

    void aShelfStartsAtTheStartEdge()
    {
        show(Qt::LeftToRight);
        QCOMPARE(inWindow(named("card0")).left(), 100.0);
        QVERIFY(inWindow(named("card1")).left() > inWindow(named("card0")).left());

        show(Qt::RightToLeft);
        QCOMPARE(inWindow(named("card0")).right(), 800.0);
        QVERIFY(inWindow(named("card1")).right() < inWindow(named("card0")).right());
    }

    void aCardGridFillsItsWidth()
    {
        show(Qt::LeftToRight);
        const int columns = item("grid")->property("columns").toInt();
        const QString lastInRow = QStringLiteral("cell%1").arg(columns - 1);
        QCOMPARE(inWindow(named("cell0")).left(), 100.0);
        QCOMPARE(inWindow(named(lastInRow)).right(), 800.0);

        show(Qt::RightToLeft);
        QCOMPARE(inWindow(named("cell0")).right(), 800.0);
        QCOMPARE(inWindow(named(lastInRow)).left(), 100.0);
        QCOMPARE(inWindow(named(lastInRow)).top(), inWindow(named("cell0")).top());
    }

    void aCardGridKeepsItsLastColumnAtAnyWidth_data()
    {
        QTest::addColumn<Qt::LayoutDirection>("direction");
        QTest::addColumn<int>("minimumCardWidth");
        QTest::newRow("small cards") << Qt::LeftToRight << 160;
        QTest::newRow("tall cards") << Qt::LeftToRight << 232;
        QTest::newRow("small cards, right to left") << Qt::RightToLeft << 160;
        QTest::newRow("tall cards, right to left") << Qt::RightToLeft << 232;
    }

    void aCardGridKeepsItsLastColumnAtAnyWidth()
    {
        QFETCH(const Qt::LayoutDirection, direction);
        QFETCH(const int, minimumCardWidth);
        show(direction);
        QQuickItem* grid = item("grid");
        grid->setProperty("minimumCardWidth", minimumCardWidth);
        for (int step = 0; step < 600; ++step) {
            // The widths of a screen at 125 percent.
            grid->setWidth(520 + step * 0.8);
            QCoreApplication::processEvents();
            QVERIFY(QMetaObject::invokeMethod(grid, "forceLayout"));
            const int columns = grid->property("columns").toInt();
            const QString lastInRow = QStringLiteral("cell%1").arg(columns - 1);
            QVERIFY2(inWindow(named(lastInRow)).top() == inWindow(named("cell0")).top(),
                     qPrintable(QString::number(grid->width())));

            const QString leftmost = direction == Qt::RightToLeft ? lastInRow : QStringLiteral("cell0");
            QVERIFY2(std::abs(inWindow(named(leftmost)).left() - 100.0) < 0.001,
                     qPrintable(QString::number(grid->width())));
        }
    }

    void aMenuOpensFromItsStartEdge()
    {
        show(Qt::LeftToRight);
        QCOMPARE(openedMenu().left(), 400.0);
        QVERIFY(!m_window->property("menuMirrored").toBool());

        show(Qt::RightToLeft);
        QCOMPARE(openedMenu().right(), 400.0);
        QVERIFY(m_window->property("menuMirrored").toBool());
    }

    // Windows answers presses and snapping by the places reported to it.
    void theCaptionButtonsAreReportedWhereTheyAreDrawn()
    {
        show(Qt::LeftToRight);
        QTRY_COMPARE(m_chrome.closeButton.right(), 900.0);
        QCOMPARE(m_chrome.maximizeButton.right(), m_chrome.closeButton.left());
        QCOMPARE(m_chrome.minimizeButton.right(), m_chrome.maximizeButton.left());

        show(Qt::RightToLeft);
        QTRY_COMPARE(m_chrome.closeButton.left(), 0.0);
        QTRY_COMPARE(m_chrome.maximizeButton.left(), m_chrome.closeButton.right());
        QCOMPARE(m_chrome.minimizeButton.left(), m_chrome.maximizeButton.right());
    }

private:
    void show(Qt::LayoutDirection direction)
    {
        m_window.reset();
        QGuiApplication::setLayoutDirection(direction);
        m_engine = std::make_unique<QQmlEngine>();
        QQmlComponent component(m_engine.get());
        component.setData(PartsQml, QUrl());
        m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
        QVERIFY2(m_window, qPrintable(component.errorString()));
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
        QTRY_VERIFY(findNamed(m_window->contentItem(), QStringLiteral("cell0")));
    }

    QQuickItem* item(const char* name) const { return m_window->property(name).value<QQuickItem*>(); }
    QQuickItem* named(const QString& name) const { return findNamed(m_window->contentItem(), name); }

    // Which way the chevron's tip points from the icon's centre.
    static QPointF chevronTip(QQuickItem* icon)
    {
        QQuickItem* drawing = icon->childItems().constFirst();
        const QPointF centre(drawing->width() / 2, drawing->height() / 2);
        const QPointF tip = drawing->mapToScene(centre + QPointF(6, 0)) - drawing->mapToScene(centre);
        return {std::round(tip.x()), std::round(tip.y())};
    }

    double valueAfterRightKey()
    {
        QQuickItem* slider = item("slider");
        slider->forceActiveFocus(Qt::TabFocusReason);
        // Once let go of, the slider shows its source's value again.
        QTest::keyPress(m_window.get(), Qt::Key_Right);
        const double value = std::round(slider->property("value").toDouble() * 10) / 10;
        QTest::keyRelease(m_window.get(), Qt::Key_Right);
        return value;
    }

    double hoverRatioNearTheLeft()
    {
        const QPointF nearTheLeft = item("slider")->mapToScene(QPointF(20, 8));
        QTest::mouseMove(m_window.get(), QPoint(5, 600));
        QTest::mouseMove(m_window.get(), nearTheLeft.toPoint());
        QTest::qWait(50);
        return item("slider")->property("hoverRatio").toDouble();
    }

    QRectF openedMenu()
    {
        QObject* menu = m_window->property("menu").value<QObject*>();
        QMetaObject::invokeMethod(menu, "openAt", QVariant(400), QVariant(100));
        QTest::qWait(300);
        return {menu->property("x").toReal(), menu->property("y").toReal(), menu->property("width").toReal(), 1};
    }

    FakeChrome m_chrome;
    lmp::ui::WindowChromeViewModel m_chromeModel{&m_chrome};
    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

QTEST_MAIN(RightToLeftTest)
#include "tst_right_to_left.moc"
