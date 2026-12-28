#include <QObject>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QTest>

#include "platform/windows/WindowsWindowPlacement.h"

#include <windows.h>

using lmp::platform::windows::WindowsWindowPlacement;

namespace {

constexpr QSize kSize(900, 700);
constexpr QPoint kStart(40, 30);

} // namespace

class WindowsWindowPlacementTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void aPlaceOnTheScreenIsUsed();
    void aCornerThatOnlyJustShowsIsNotUsed();
    void aPlaceOnNoScreenIsNotUsed();

private:
    [[nodiscard]] QRect frameAfterApplying(const QPoint& position);
    [[nodiscard]] static QRect mainScreen();

    HWND m_window = nullptr;
};

void WindowsWindowPlacementTest::init()
{
    // It never shows.
    m_window = CreateWindowExW(0, L"STATIC", nullptr, WS_POPUP, kStart.x(), kStart.y(), 800, 600, nullptr, nullptr,
                               nullptr, nullptr);
    QVERIFY(m_window != nullptr);
}

void WindowsWindowPlacementTest::cleanup()
{
    DestroyWindow(m_window);
}

void WindowsWindowPlacementTest::aPlaceOnTheScreenIsUsed()
{
    const QPoint position = mainScreen().topLeft() + QPoint(100, 80);
    QCOMPARE(frameAfterApplying(position), QRect(position, kSize));
}

void WindowsWindowPlacementTest::aCornerThatOnlyJustShowsIsNotUsed()
{
    QCOMPARE(frameAfterApplying(mainScreen().bottomRight() - QPoint(8, 0)), QRect(kStart, kSize));
}

void WindowsWindowPlacementTest::aPlaceOnNoScreenIsNotUsed()
{
    QCOMPARE(frameAfterApplying(QPoint(-30000, -30000)), QRect(kStart, kSize));
}

QRect WindowsWindowPlacementTest::frameAfterApplying(const QPoint& position)
{
    WindowsWindowPlacement placement;
    const auto handle = reinterpret_cast<quintptr>(m_window);
    placement.apply(handle, kSize, position);
    return placement.frame(handle).value_or(QRect());
}

QRect WindowsWindowPlacementTest::mainScreen()
{
    return QRect(0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
}

QTEST_GUILESS_MAIN(WindowsWindowPlacementTest)
#include "tst_windows_window_placement.moc"
