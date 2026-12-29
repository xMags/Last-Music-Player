#pragma once

#include <QElapsedTimer>

namespace lmp::ui {

// Where playback is at any moment, between the reports of a player that only
// tells it now and then. Without a report for LongestGapMs it stands still.
class SmoothPosition {
public:
    static constexpr qint64 LongestGapMs = 1500;

    void report(qint64 positionMs, bool isMoving);
    [[nodiscard]] qint64 now() const;
    [[nodiscard]] bool isMoving() const { return m_isMoving; }

private:
    // A report this close behind what was shown is the player's own unevenness.
    static constexpr qint64 JitterMs = 120;

    qint64 m_reportedMs = 0;
    bool m_isMoving = false;
    QElapsedTimer m_sinceReport;
};

} // namespace lmp::ui
