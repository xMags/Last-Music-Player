#pragma once

#include <QDeadlineTimer>
#include <QHash>
#include <QString>

#include <chrono>

namespace lmp::ui {

// How much longer each radio station's logo is waited for, counted from when it
// was first asked for: a station scrolled back into view does not wait all over
// again for a server that is gone.
//
// GUI thread only.
class StationLogoWaits {
public:
    // Many stations name a logo on a server that is gone, which the artwork
    // service keeps trying for minutes. The station shows its radio instead;
    // working logos took at most 2.3 s.
    static constexpr std::chrono::milliseconds LongestWait{4000};
    // From then on a logo gets a new chance.
    static constexpr std::chrono::minutes RetryAfter{10};

    // Zero for a logo that was given up on.
    [[nodiscard]] std::chrono::milliseconds left(const QString& url);
    void giveUp(const QString& url);
    // The logo came.
    void forget(const QString& url) { m_waits.remove(url); }

private:
    // Both have passed for a logo that was never asked for.
    struct Wait {
        QDeadlineTimer until;
        QDeadlineTimer retryAt;
    };

    QHash<QString, Wait> m_waits;
};

} // namespace lmp::ui
