#include "ui/images/StationLogoWaits.h"

namespace lmp::ui {

std::chrono::milliseconds StationLogoWaits::left(const QString& url)
{
    Wait& wait = m_waits[url];
    if (wait.retryAt.hasExpired()) {
        wait = {.until = QDeadlineTimer(LongestWait), .retryAt = QDeadlineTimer(RetryAfter)};
    }
    return std::chrono::ceil<std::chrono::milliseconds>(wait.until.remainingTimeAsDuration());
}

void StationLogoWaits::giveUp(const QString& url)
{
    if (const auto wait = m_waits.find(url); wait != m_waits.end()) {
        wait->until = QDeadlineTimer();
    }
}

} // namespace lmp::ui
