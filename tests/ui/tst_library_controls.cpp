#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char ControlsQml[] = R"(
import QtQuick
import LastMusicPlayer

Item {
    id: host

    property var found: []
    property int closes: 0
    property int adds: 0

    width: 400
    height: 400

    FindField {
        objectName: "field"
        placeholderText: "Find in Songs"
        onQueryCommitted: text => {
            host.found = host.found.concat([text])
            query = text
        }
        onClosed: host.closes++
    }

    SidebarFold {
        objectName: "fold"
        y: 100
        width: 300
        title: "Library"
        iconName: "nav-library"
        activeIconName: "nav-library-active"
        addLabel: "New playlist"
        holdsActive: true
        count: 3
        countLabel: "3 downloading"
        onToggled: open = !open
        onAddRequested: host.adds++

        Rectangle {
            objectName: "page"
            width: 300
            height: 38
        }
    }

    SegmentedControl {
        objectName: "tabs"
        y: 300
        width: 300
        choices: ["Up Next", "History"]
        currentIndex: 1
    }
}
)";

// Within the sidebar's row: its name, and its "+" 38 from the end.
constexpr QPoint FoldName(80, 119);
constexpr QPoint FoldAdd(248, 119);

} // namespace

// The Library's own controls: the search field in its bar and the sidebar's
// rows that fold their pages away.
class LibraryControlsTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void typingSearchesOncePaused();
    void enterSearchesAtOnce();
    void escapeEmptiesThenCloses();
    void aRowFoldsItsPagesAway();
    void onlyAFoldedRowSpeaksForItsPages();
    void addingLeavesTheRowAsItIs();
    void aRenamedTabLeavesTheChosenOne();

private:
    [[nodiscard]] QQuickItem* item(const char* name) const { return m_host->findChild<QQuickItem*>(QLatin1StringView(name)); }
    [[nodiscard]] QStringList found() const { return m_host->property("found").toStringList(); }
    void click(QPoint at) { QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, at); }
    void typeInField(const QString& text);

    QQmlEngine m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QQuickItem> m_host;
};

void LibraryControlsTest::init()
{
    m_host.reset();
    m_window = std::make_unique<QQuickWindow>();
    m_window->resize(400, 400);
    QQmlComponent component(&m_engine);
    component.setData(ControlsQml, QUrl());
    m_host.reset(qobject_cast<QQuickItem*>(component.create()));
    QVERIFY2(m_host, qPrintable(component.errorString()));
    m_host->setParentItem(m_window->contentItem());
    m_window->show();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
}

void LibraryControlsTest::typeInField(const QString& text)
{
    item("field")->forceActiveFocus(Qt::OtherFocusReason);
    for (const QChar letter : text) {
        QTest::keyClick(m_window.get(), letter.toLatin1());
    }
}

void LibraryControlsTest::typingSearchesOncePaused()
{
    typeInField(QStringLiteral("rain"));
    QCOMPARE(found(), QStringList());
    QTRY_COMPARE(found(), QStringList{QStringLiteral("rain")});
}

void LibraryControlsTest::enterSearchesAtOnce()
{
    typeInField(QStringLiteral("rain"));
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(found(), QStringList{QStringLiteral("rain")});
}

void LibraryControlsTest::escapeEmptiesThenCloses()
{
    typeInField(QStringLiteral("rain"));
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(found().constLast(), QString());
    QCOMPARE(m_host->property("closes").toInt(), 0);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(m_host->property("closes").toInt(), 1);
}

void LibraryControlsTest::aRowFoldsItsPagesAway()
{
    const qreal openHeight = item("fold")->height();
    QVERIFY(item("page")->isVisible());
    click(FoldName);
    QTRY_VERIFY(!item("page")->isVisible());
    QTRY_COMPARE(item("fold")->height(), openHeight - 40);
    click(FoldName);
    QTRY_COMPARE(item("fold")->height(), openHeight);
    QVERIFY(item("page")->isVisible());
}

void LibraryControlsTest::onlyAFoldedRowSpeaksForItsPages()
{
    QVERIFY(!item("fold")->property("lit").toBool());
    click(FoldName);
    QVERIFY(item("fold")->property("lit").toBool());
}

void LibraryControlsTest::addingLeavesTheRowAsItIs()
{
    click(FoldAdd);
    QCOMPARE(m_host->property("adds").toInt(), 1);
    QVERIFY(item("fold")->property("open").toBool());
}

void LibraryControlsTest::aRenamedTabLeavesTheChosenOne()
{
    QQuickItem* tabs = item("tabs");
    const auto strip = [tabs]() {
        for (QQuickItem* child : tabs->childItems()) {
            if (child->property("currentIndex").isValid()) {
                return child;
            }
        }
        return static_cast<QQuickItem*>(nullptr);
    };
    QVERIFY(strip());
    QCOMPARE(strip()->property("currentIndex").toInt(), 1);

    tabs->setProperty("choices", QStringList({QStringLiteral("Stations"), QStringLiteral("History")}));
    QCOMPARE(strip()->property("currentIndex").toInt(), 1);

    // It still follows what is chosen.
    tabs->setProperty("currentIndex", 0);
    QCOMPARE(strip()->property("currentIndex").toInt(), 0);
}

QTEST_MAIN(LibraryControlsTest)
#include "tst_library_controls.moc"
