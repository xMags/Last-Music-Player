#include "platform/windows/WindowsWindowPlacement.h"

#include <windows.h>

#include "core/app/WindowPlacement.h"

namespace lmp::platform::windows {

namespace {

HWND handleOf(quintptr window)
{
    return reinterpret_cast<HWND>(window); // a WId is the HWND on Windows
}

// The monitor the window was on may be gone, or show only a sliver of it.
bool reachableOnSomeMonitor(const QRect& frame)
{
    const RECT rect{frame.x(), frame.y(), frame.x() + frame.width(), frame.y() + core::WindowPlacement::GrabHeight};
    const HMONITOR monitor = MonitorFromRect(&rect, MONITOR_DEFAULTTONULL);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (monitor == nullptr || !GetMonitorInfoW(monitor, &info)) {
        return false;
    }
    const RECT& work = info.rcWork;
    const QRect workArea(work.left, work.top, work.right - work.left, work.bottom - work.top);
    return core::WindowPlacement::reachable(frame, workArea);
}

} // namespace

std::optional<QRect> WindowsWindowPlacement::frame(quintptr window) const
{
    const HWND hwnd = handleOf(window);
    if (hwnd == nullptr || IsIconic(hwnd)) {
        return std::nullopt;
    }
    RECT rect{};
    if (!GetWindowRect(hwnd, &rect)) {
        return std::nullopt;
    }
    return QRect(QPoint(rect.left, rect.top), QSize(rect.right - rect.left, rect.bottom - rect.top));
}

bool WindowsWindowPlacement::maximized(quintptr window) const
{
    const HWND hwnd = handleOf(window);
    return hwnd != nullptr && !IsIconic(hwnd) && IsZoomed(hwnd) != FALSE;
}

void WindowsWindowPlacement::apply(quintptr window, const QSize& size, const std::optional<QPoint>& position)
{
    const HWND hwnd = handleOf(window);
    if (hwnd == nullptr || !size.isValid()) {
        return;
    }
    const bool keepsPosition = position && reachableOnSomeMonitor(QRect(*position, size));
    const QPoint corner = keepsPosition ? *position : QPoint();
    const UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | (keepsPosition ? 0U : SWP_NOMOVE);
    SetWindowPos(hwnd, nullptr, corner.x(), corner.y(), size.width(), size.height(), flags);
}

} // namespace lmp::platform::windows
