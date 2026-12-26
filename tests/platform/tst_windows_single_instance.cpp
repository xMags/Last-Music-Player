#include <QObject>
#include <QString>
#include <QTest>
#include <QUuid>

#include "platform/windows/WindowsSingleInstance.h"

#include <windows.h>

using lmp::platform::windows::WindowsSingleInstance;

class WindowsSingleInstanceTest : public QObject {
    Q_OBJECT

private slots:
    void secondClaimFailsWhileTheFirstHoldsIt();
    void claimIsReleasedOnDestruction();
    void activatingWithoutAWindowDoesNothing();
    void activatingReachesOnlyTheWindowOfTheSameCopy();

private:
    // A name no other process uses, so the test never meets a running app.
    static QString uniqueMutexName()
    {
        return QStringLiteral("Local\\LmpSingleInstanceTest.")
            + QUuid::createUuid().toString(QUuid::WithoutBraces);
    }

    // A window that never shows, enough to receive messages.
    static HWND createHiddenWindow()
    {
        return CreateWindowExW(0, L"STATIC", nullptr, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);
    }

    static bool takeActivation(HWND window)
    {
        const UINT message = WindowsSingleInstance::activationMessage();
        MSG taken;
        return PeekMessageW(&taken, window, message, message, PM_REMOVE) != FALSE;
    }
};

void WindowsSingleInstanceTest::secondClaimFailsWhileTheFirstHoldsIt()
{
    const QString name = uniqueMutexName();
    WindowsSingleInstance first(name, QStringLiteral("unused"));
    WindowsSingleInstance second(name, QStringLiteral("unused"));
    QVERIFY(first.tryAcquire());
    QVERIFY(first.tryAcquire()); // asking again keeps the claim
    QVERIFY(!second.tryAcquire());
}

void WindowsSingleInstanceTest::claimIsReleasedOnDestruction()
{
    const QString name = uniqueMutexName();
    {
        WindowsSingleInstance first(name, QStringLiteral("unused"));
        QVERIFY(first.tryAcquire());
    }
    WindowsSingleInstance next(name, QStringLiteral("unused"));
    QVERIFY(next.tryAcquire());
}

void WindowsSingleInstanceTest::activatingWithoutAWindowDoesNothing()
{
    WindowsSingleInstance instance(uniqueMutexName(),
                                   QUuid::createUuid().toString(QUuid::WithoutBraces));
    instance.activateExistingWindow();
    QVERIFY(true);
}

void WindowsSingleInstanceTest::activatingReachesOnlyTheWindowOfTheSameCopy()
{
    const QString name = uniqueMutexName();
    const WindowsSingleInstance running(name, QStringLiteral("unused"));
    const WindowsSingleInstance other(uniqueMutexName(), QStringLiteral("unused"));
    HWND runningWindow = createHiddenWindow();
    HWND otherWindow = createHiddenWindow();
    QVERIFY(runningWindow != nullptr && otherWindow != nullptr);
    running.markMainWindow(reinterpret_cast<quintptr>(runningWindow));
    other.markMainWindow(reinterpret_cast<quintptr>(otherWindow));

    WindowsSingleInstance second(name, QUuid::createUuid().toString(QUuid::WithoutBraces));
    second.activateExistingWindow();

    QVERIFY(takeActivation(runningWindow));
    QVERIFY(!takeActivation(otherWindow));
    DestroyWindow(runningWindow);
    DestroyWindow(otherWindow);
}

QTEST_GUILESS_MAIN(WindowsSingleInstanceTest)
#include "tst_windows_single_instance.moc"
