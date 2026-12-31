#pragma once

#include <QString>

class QQuickWindow;

namespace lmp::app {

// What the app holds on to at one moment, for finding what is never let go
// (the Debug build's --measure).
struct MemoryUse {
    // Memory only this app uses, and the part of it in Windows' heaps.
    double privateMegabytes = 0;
    double heapMegabytes = 0;
    int handles = 0;
    // Everything in the window's tree, shown or not.
    int items = 0;

    [[nodiscard]] static MemoryUse now(const QQuickWindow& window);
    [[nodiscard]] QString text() const;
};

} // namespace lmp::app
