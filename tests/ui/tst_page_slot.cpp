#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "ui/navigation/Navigator.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char SlotQml[] = R"(
import QtQuick
import LastMusicPlayer

PageSlot {
    id: slot

    property int visits: 0
    property int departures: 0
    property int created: 0

    selected: App.navigator.currentKind === Route.Library
    width: 300
    height: 200
    sourceComponent: RetainedPage {
        id: page

        Component.onCompleted: slot.created++
        onVisitStarted: slot.visits++
        onVisitEnded: slot.departures++

        Flickable {
            id: list

            objectName: "list"
            anchors.fill: parent
            contentHeight: 2000
        }

        ScrollMemory {
            retainedPage: page
            target: list
        }
    }
}
)";

using lmp::ui::AppRoot;
using lmp::ui::Navigator;
using lmp::ui::Route;

} // namespace

class PageSlotTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void createsOnceAndRestoresOnlyItsOwnEntry();
    void discardsHiddenPagesAndDefersDiscardOfCurrentPage();
    void opensAnInitiallySelectedPage();
    void restoresAdjacentEntriesForTheSamePage();

private:
    void open(Route::Kind kind) { m_navigator->openView(static_cast<int>(kind)); }
    QQuickItem* list() const { return m_slot->findChild<QQuickItem*>(QStringLiteral("list")); }

    std::unique_ptr<Navigator> m_navigator;
    std::unique_ptr<AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    QQuickWindow m_window;
    std::unique_ptr<QQuickItem> m_slot;
};

void PageSlotTest::init()
{
    m_slot.reset();
    m_engine.reset();
    m_app.reset();
    m_navigator = std::make_unique<Navigator>();
    m_app = std::make_unique<AppRoot>(AppRoot::Parts{.navigator = m_navigator.get()});
    AppRoot::registerInstance(m_app.get());
    m_engine = std::make_unique<QQmlEngine>();

    QQmlComponent component(m_engine.get());
    component.setData(SlotQml, QUrl());
    m_slot.reset(qobject_cast<QQuickItem*>(component.create()));
    QVERIFY2(m_slot, qPrintable(component.errorString()));
    m_slot->setParentItem(m_window.contentItem());
}

void PageSlotTest::createsOnceAndRestoresOnlyItsOwnEntry()
{
    QCOMPARE(m_slot->property("created").toInt(), 0);
    open(Route::Kind::Library);
    QPointer<QQuickItem> original = list();
    QVERIFY(original && original->isVisible());
    QCoreApplication::processEvents();
    original->setProperty("contentY", 370);

    open(Route::Kind::Browse);
    QCOMPARE(m_slot->property("departures").toInt(), 1);
    QVERIFY(original && !original->isVisible());
    original->setProperty("contentY", 80);
    m_navigator->setCurrentScrollOffset(125);

    open(Route::Kind::Library);
    QTRY_COMPARE(original->property("contentY").toReal(), 0.0);
    m_navigator->back();
    QCOMPARE(m_navigator->returnScrollOffset(), 125.0);
    m_navigator->back();
    QTRY_COMPARE(original->property("contentY").toReal(), 370.0);
    QVERIFY(original->isVisible());
    QCOMPARE(m_slot->property("visits").toInt(), 3);
    QCOMPARE(m_slot->property("created").toInt(), 1);
}

void PageSlotTest::discardsHiddenPagesAndDefersDiscardOfCurrentPage()
{
    open(Route::Kind::Library);
    QPointer<QQuickItem> first = list();
    QVERIFY(first);
    open(Route::Kind::Settings);
    QVERIFY(QMetaObject::invokeMethod(m_slot.get(), "invalidate"));
    QTRY_VERIFY(!first);

    open(Route::Kind::Library);
    QPointer<QQuickItem> second = list();
    QVERIFY(second);
    QVERIFY(QMetaObject::invokeMethod(m_slot.get(), "invalidate"));
    QVERIFY(second && second->isVisible());
    QVERIFY(second->parentItem()->property("current").toBool());
    open(Route::Kind::Browse);
    QTRY_VERIFY(!second);
}

void PageSlotTest::opensAnInitiallySelectedPage()
{
    open(Route::Kind::Library);
    QQmlComponent component(m_engine.get());
    component.setData(SlotQml, QUrl());
    const std::unique_ptr<QObject> slot(component.create());
    QVERIFY2(slot, qPrintable(component.errorString()));
    QCOMPARE(slot->property("created").toInt(), 1);
    QCOMPARE(slot->property("visits").toInt(), 1);
}

void PageSlotTest::restoresAdjacentEntriesForTheSamePage()
{
    open(Route::Kind::Library);
    QVERIFY(list());
    QCoreApplication::processEvents();
    list()->setProperty("contentY", 190);
    open(Route::Kind::Library);
    QTRY_COMPARE(list()->property("contentY").toReal(), 0.0);
    m_navigator->back();
    QTRY_COMPARE(list()->property("contentY").toReal(), 190.0);
    QCOMPARE(m_slot->property("created").toInt(), 1);
}

QTEST_MAIN(PageSlotTest)
#include "tst_page_slot.moc"
