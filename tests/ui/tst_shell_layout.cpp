#include <QObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "core/settings/SettingsStore.h"
#include "ui/shell/ShellLayoutViewModel.h"

using lmp::ui::ShellLayoutViewModel;
using Panel = ShellLayoutViewModel::Panel;
using QueueTab = ShellLayoutViewModel::QueueTab;

// Each threshold is checked one pixel on either side.
class ShellLayoutTest : public QObject {
    Q_OBJECT

private slots:
    void sidebarWidthSteps();
    void panelWidthIsCappedAt88Percent();
    void onePanelTakesTheOthersPlace();
    void connectGivesBackWhatItCovered();
    void historyOpensInTheQueuesPanel();
    void panelIsKeptBetweenRuns();
    void aNarrowWindowStartsWithoutThePanel();
};

void ShellLayoutTest::sidebarWidthSteps()
{
    ShellLayoutViewModel layout;
    layout.setWindowWidth(1180);
    QCOMPARE(layout.sidebarWidth(), 290);
    layout.setWindowWidth(1179);
    QCOMPARE(layout.sidebarWidth(), 240);
    layout.setWindowWidth(900);
    QCOMPARE(layout.sidebarWidth(), 240);
    QVERIFY(!layout.sidebarCollapsed());
    layout.setWindowWidth(899);
    QCOMPARE(layout.sidebarWidth(), 64);
    QVERIFY(layout.sidebarCollapsed());
}

void ShellLayoutTest::panelWidthIsCappedAt88Percent()
{
    ShellLayoutViewModel layout;
    layout.setWindowWidth(1000);
    QCOMPARE(layout.panelWidth(), 380.0);
    layout.setWindowWidth(400);
    QCOMPARE(layout.panelWidth(), 352.0);
}

void ShellLayoutTest::onePanelTakesTheOthersPlace()
{
    ShellLayoutViewModel layout;
    QSignalSpy changed(&layout, &ShellLayoutViewModel::panelChanged);
    layout.setWindowWidth(1300);
    QCOMPARE(layout.panel(), Panel::Closed);
    layout.openPanel(Panel::Queue);
    layout.openPanel(Panel::Lyrics);
    QCOMPARE(layout.panel(), Panel::Lyrics);
    // The window's width is no reason to open or close it.
    layout.setWindowWidth(1000);
    QCOMPARE(layout.panel(), Panel::Lyrics);
    layout.closePanel();
    QCOMPARE(layout.panel(), Panel::Closed);
    QCOMPARE(changed.count(), 3);
}

void ShellLayoutTest::connectGivesBackWhatItCovered()
{
    ShellLayoutViewModel layout;
    layout.setWindowWidth(1300);
    layout.toggleConnect();
    QCOMPARE(layout.panel(), Panel::Connect);
    layout.toggleConnect();
    QCOMPARE(layout.panel(), Panel::Closed);

    layout.openPanel(Panel::Lyrics);
    layout.toggleConnect();
    layout.closeConnect();
    QCOMPARE(layout.panel(), Panel::Lyrics);
    // With no devices on show there is nothing to close.
    layout.closeConnect();
    QCOMPARE(layout.panel(), Panel::Lyrics);
}

void ShellLayoutTest::historyOpensInTheQueuesPanel()
{
    ShellLayoutViewModel layout;
    layout.setWindowWidth(1300);
    layout.openPanel(Panel::Lyrics);
    layout.openHistory();
    QCOMPARE(layout.panel(), Panel::Queue);
    QCOMPARE(layout.queueTab(), QueueTab::History);
}

void ShellLayoutTest::panelIsKeptBetweenRuns()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    lmp::core::SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
    {
        ShellLayoutViewModel layout(&settings);
        layout.setWindowWidth(1400);
        QCOMPARE(layout.panel(), Panel::Closed);
        QCOMPARE(layout.queueTab(), QueueTab::UpNext);
        layout.openHistory();
        // The devices are looked at in passing: not a choice to keep.
        layout.toggleConnect();
    }
    {
        ShellLayoutViewModel layout(&settings);
        layout.setWindowWidth(1400);
        QCOMPARE(layout.panel(), Panel::Queue);
        QCOMPARE(layout.queueTab(), QueueTab::History);
        layout.openPanel(Panel::Lyrics);
    }
    {
        ShellLayoutViewModel layout(&settings);
        layout.setWindowWidth(1400);
        QCOMPARE(layout.panel(), Panel::Lyrics);
        layout.closePanel();
    }
    ShellLayoutViewModel layout(&settings);
    layout.setWindowWidth(1400);
    QCOMPARE(layout.panel(), Panel::Closed);
}

void ShellLayoutTest::aNarrowWindowStartsWithoutThePanel()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    lmp::core::SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
    ShellLayoutViewModel(&settings).openPanel(Panel::Queue);

    ShellLayoutViewModel narrow(&settings);
    narrow.setWindowWidth(1179);
    QVERIFY(!narrow.panelBesidePage());
    QCOMPARE(narrow.panel(), Panel::Closed);
    ShellLayoutViewModel wide(&settings);
    wide.setWindowWidth(1180);
    QVERIFY(wide.panelBesidePage());
    QCOMPARE(wide.panel(), Panel::Queue);
}

QTEST_GUILESS_MAIN(ShellLayoutTest)
#include "tst_shell_layout.moc"
