#include "ui/player/SmoothPosition.h"

#include <algorithm>

namespace lmp::ui {

void SmoothPosition::report(qint64 positionMs, bool isMoving)
{
    const qint64 shownMs = now();
    const bool isJitter = m_isMoving && isMoving && positionMs < shownMs && shownMs - positionMs <= JitterMs;
    // Meets the player halfway, so the light neither jumps back nor drifts ahead.
    m_reportedMs = isJitter ? (positionMs + shownMs) / 2 : positionMs;
    m_isMoving = isMoving;
    m_sinceReport.start();
}

qint64 SmoothPosition::now() const
{
    if (!m_isMoving || !m_sinceReport.isValid()) {
        return m_reportedMs;
    }
    return m_reportedMs + std::min(m_sinceReport.elapsed(), LongestGapMs);
}

} // namespace lmp::ui
