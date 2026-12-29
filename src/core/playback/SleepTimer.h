#pragma once

#include "core/playback/PlaybackClock.h"

#include <QObject>

#include <array>
#include <cstdint>
#include <memory>

namespace lmp::core {

// One timer for the session. Only the countdown changes output gain. The
// end-of-track choice is consumed by the player at a natural end.
class SleepTimer final : public QObject {
    Q_OBJECT

public:
    static constexpr std::array Durations{15, 30, 45, 60};

    explicit SleepTimer(PlaybackClock& clock);

    void start(int minutes);
    void stopAtEnd();
    void cancel();

    [[nodiscard]] bool active() const noexcept { return m_minutes != 0 || m_atEnd; }
    [[nodiscard]] bool stopsAtEnd() const noexcept { return m_atEnd; }
    [[nodiscard]] int minutes() const noexcept { return m_minutes; }
    [[nodiscard]] int remainingSeconds() const noexcept;
    [[nodiscard]] double gain() const noexcept { return m_gain; }

signals:
    void changed();
    void countdownChanged();
    void gainChanged();
    void expired();

private:
    void tick();
    void setGain(double gain);
    [[nodiscard]] std::uint64_t remainingMs() const noexcept;

    PlaybackClock& m_clock;
    std::unique_ptr<PlaybackTimer> m_tick;
    std::uint64_t m_deadline = 0;
    int m_minutes = 0;
    bool m_atEnd = false;
    double m_gain = 1.0;
};

} // namespace lmp::core
