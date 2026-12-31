#include "app/MemoryUse.h"

#include <QList>
#include <QQuickItem>
#include <QQuickWindow>

#include <array>

#include <windows.h>
#include <psapi.h>

namespace lmp::app {

namespace {

constexpr double BytesPerMegabyte = 1024.0 * 1024.0;

[[nodiscard]] double privateMegabytes()
{
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof(counters);
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) == FALSE) {
        return 0;
    }
    return static_cast<double>(counters.PagefileUsage) / BytesPerMegabyte;
}

[[nodiscard]] double heapMegabytes()
{
    constexpr DWORD MostHeaps = 256;
    std::array<HANDLE, MostHeaps> heaps{};
    const DWORD count = GetProcessHeaps(MostHeaps, heaps.data());
    SIZE_T allocated = 0;
    for (DWORD index = 0; index < count && index < MostHeaps; ++index) {
        HEAP_SUMMARY summary{};
        summary.cb = sizeof(summary);
        if (HeapSummary(heaps.at(index), 0, &summary) != FALSE) {
            allocated += summary.cbAllocated;
        }
    }
    return static_cast<double>(allocated) / BytesPerMegabyte;
}

[[nodiscard]] int handleCount()
{
    DWORD count = 0;
    return GetProcessHandleCount(GetCurrentProcess(), &count) != FALSE ? static_cast<int>(count) : 0;
}

[[nodiscard]] int itemsUnder(const QQuickItem& item)
{
    int count = 1;
    const QList<QQuickItem*> children = item.childItems();
    for (const QQuickItem* child : children) {
        count += itemsUnder(*child);
    }
    return count;
}

} // namespace

MemoryUse MemoryUse::now(const QQuickWindow& window)
{
    return {.privateMegabytes = ::lmp::app::privateMegabytes(),
            .heapMegabytes = ::lmp::app::heapMegabytes(),
            .handles = handleCount(),
            .items = itemsUnder(*window.contentItem())};
}

QString MemoryUse::text() const
{
    return QString::asprintf("memory %6.1f MB heaps %6.1f MB handles %4d items %5d", privateMegabytes, heapMegabytes,
                             handles, items);
}

} // namespace lmp::app
