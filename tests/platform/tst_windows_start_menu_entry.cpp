#include <QCoreApplication>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <objbase.h>

#include "platform/windows/WindowsStartMenuEntry.h"

using lmp::platform::windows::WindowsStartMenuEntry;

// The shortcut that gives a copy without an installer its name, written to a folder of the
// test's own and never to the Start menu.
class WindowsStartMenuEntryTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))); }
    void cleanupTestCase() { CoUninitialize(); }

    void aWrittenShortcutKeepsItsProgramAndId();
    void aMissingShortcutReadsAsNothing();
};

void WindowsStartMenuEntryTest::aWrittenShortcutKeepsItsProgramAndId()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString file = folder.filePath(QStringLiteral("Test player.lnk"));
    const QString program = QCoreApplication::applicationFilePath();

    QVERIFY(WindowsStartMenuEntry::write(file, {.program = program, .appUserModelId = QStringLiteral("Test.Player")}));

    const WindowsStartMenuEntry::Shortcut shortcut = WindowsStartMenuEntry::read(file);
    QCOMPARE(QFileInfo(shortcut.program), QFileInfo(program));
    QCOMPARE(shortcut.appUserModelId, QStringLiteral("Test.Player"));
}

void WindowsStartMenuEntryTest::aMissingShortcutReadsAsNothing()
{
    const WindowsStartMenuEntry::Shortcut shortcut = WindowsStartMenuEntry::read(QStringLiteral("C:/no/such.lnk"));
    QVERIFY(shortcut.program.isEmpty());
    QVERIFY(shortcut.appUserModelId.isEmpty());
}

QTEST_GUILESS_MAIN(WindowsStartMenuEntryTest)
#include "tst_windows_start_menu_entry.moc"
