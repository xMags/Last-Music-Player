#pragma once

// Internal to the Windows audio player, like WindowsAudioPlayerNative.h.

#include "core/playback/SoundFrameSplitter.h"

#include <chrono>
#include <deque>
#include <mutex>
#include <optional>

#pragma warning(push, 0)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Core.h>
#pragma warning(pop)

namespace lmp::platform::windows {

// The frames between the reader of a broadcast and the system's player, which
// asks for them on its own threads. Any thread.
class BroadcastQueue {
public:
    using Request = winrt::Windows::Media::Core::MediaStreamSourceSampleRequest;

    void add(core::SoundFrame frame);
    // What is in the queue is still played.
    void end();
    // At once, or when the next frame arrives.
    void answer(const Request& request);

    [[nodiscard]] double seconds() const;
    // How long the player has been waiting for a frame.
    [[nodiscard]] std::chrono::milliseconds silence() const;
    // Of what is in the queue.
    [[nodiscard]] int bitsPerSecond() const;

private:
    using Clock = std::chrono::steady_clock;
    struct Waiting {
        Request request{nullptr};
        winrt::Windows::Media::Core::MediaStreamSourceSampleRequestDeferral deferral{nullptr};
        Clock::time_point since;
    };

    // The next frame as the player takes it. Under the lock.
    [[nodiscard]] winrt::Windows::Media::Core::MediaStreamSample takeSample();

    mutable std::mutex m_mutex;
    std::deque<core::SoundFrame> m_frames;
    std::optional<Waiting> m_waiting;
    winrt::Windows::Foundation::TimeSpan m_position{0};
    double m_seconds = 0.0;
    qint64 m_bytes = 0;
    bool m_hasEnded = false;
};

} // namespace lmp::platform::windows
