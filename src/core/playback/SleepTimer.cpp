#include "core/playback/SleepTimer.h"

#include <algorithm>
#include <chrono>

namespace lmp::core {
namespace {

constexpr std::uint64_t SecondMs = 1000;
constexpr std::uint64_t FadeMs = 10 * SecondMs;
constexpr std::uint64_t FadeStepMs = 200;

} // namespace

SleepTimer::SleepTimer(PlaybackClock& clock)
    : m_clock(clock)
    , m_tick(clock.createTimer([this]() { tick(); }))
{
}

void SleepTimer::start(int minutes)
{
    if (std::ranges::find(Durations, minutes) == Durations.end()) {
        return;
    }
    m_atEnd = false;
    m_minutes = minutes;
    m_deadline = m_clock.nowMilliseconds() + static_cast<std::uint64_t>(minutes) * 60 * SecondMs;
    setGain(1.0);
    m_tick->start(std::chrono::seconds(1));
    emit changed();
}

void SleepTimer::stopAtEnd()
{
    m_tick->stop();
    m_minutes = 0;
    m_atEnd = true;
    setGain(1.0);
    emit changed();
}

void SleepTimer::cancel()
{
    if (!active()) {
        return;
    }
    m_tick->stop();
    m_minutes = 0;
    m_atEnd = false;
    setGain(1.0);
    emit changed();
}

int SleepTimer::remainingSeconds() const noexcept
{
    return static_cast<int>((remainingMs() + SecondMs - 1) / SecondMs);
}

std::uint64_t SleepTimer::remainingMs() const noexcept
{
    const auto now = m_clock.nowMilliseconds();
    return m_minutes && m_deadline > now ? m_deadline - now : 0;
}

void SleepTimer::tick()
{
    const auto left = remainingMs();
    if (!left) {
        // Pause before restoring the output, so the last instant cannot play at full volume.
        emit expired();
        cancel();
        return;
    }
    if (left <= FadeMs) {
        const double fraction = static_cast<double>(left) / FadeMs;
        setGain(fraction * fraction);
    }

    // Anchor each tick to the deadline, even after a busy or suspended window.
    const auto step = left <= FadeMs ? FadeStepMs : SecondMs;
    m_tick->start(std::chrono::milliseconds(1 + (left - 1) % step));
    emit countdownChanged();
}

void SleepTimer::setGain(double gain)
{
    if (m_gain != gain) {
        m_gain = gain;
        emit gainChanged();
    }
}

} // namespace lmp::core
