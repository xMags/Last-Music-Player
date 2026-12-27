#include "platform/windows/WindowsBroadcastQueue.h"

#include <algorithm>
#include <cstdint>
#include <utility>

#pragma warning(push, 0)
#include <winrt/Windows.Storage.Streams.h>
#pragma warning(pop)

namespace lmp::platform::windows {

namespace wf = winrt::Windows::Foundation;
namespace wmc = winrt::Windows::Media::Core;
namespace wss = winrt::Windows::Storage::Streams;

namespace {

constexpr double BitsPerByte = 8.0;

[[nodiscard]] wf::TimeSpan lengthOf(const core::SoundFrame& frame)
{
    return std::chrono::duration_cast<wf::TimeSpan>(std::chrono::duration<double>(frame.seconds()));
}

[[nodiscard]] wss::IBuffer bufferOf(const QByteArray& bytes)
{
    const auto size = static_cast<std::uint32_t>(bytes.size());
    const wss::Buffer buffer(size);
    std::copy(bytes.cbegin(), bytes.cend(), buffer.data());
    buffer.Length(size);
    return buffer;
}

} // namespace

void BroadcastQueue::add(core::SoundFrame frame)
{
    std::optional<Waiting> waiting;
    wmc::MediaStreamSample sample{nullptr};
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        m_seconds += frame.seconds();
        m_bytes += frame.bytes.size();
        m_frames.push_back(std::move(frame));
        waiting = std::exchange(m_waiting, std::nullopt);
        if (waiting) {
            sample = takeSample();
        }
    }
    // Outside the lock: the player may ask for the next one right away.
    if (waiting) {
        waiting->request.Sample(sample);
        waiting->deferral.Complete();
    }
}

void BroadcastQueue::end()
{
    std::optional<Waiting> waiting;
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        m_hasEnded = true;
        waiting = std::exchange(m_waiting, std::nullopt);
    }
    // An answer without a sample is the end.
    if (waiting) {
        waiting->deferral.Complete();
    }
}

void BroadcastQueue::answer(const Request& request)
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_frames.empty()) {
        request.Sample(takeSample());
    } else if (!m_hasEnded) {
        m_waiting = Waiting{request, request.GetDeferral(), Clock::now()};
    }
}

double BroadcastQueue::seconds() const
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    return m_seconds;
}

std::chrono::milliseconds BroadcastQueue::silence() const
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    return m_waiting ? std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - m_waiting->since)
                     : std::chrono::milliseconds{0};
}

int BroadcastQueue::bitsPerSecond() const
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    return m_seconds > 0.0 ? static_cast<int>(static_cast<double>(m_bytes) * BitsPerByte / m_seconds) : 0;
}

wmc::MediaStreamSample BroadcastQueue::takeSample()
{
    const core::SoundFrame frame = std::move(m_frames.front());
    m_frames.pop_front();
    m_seconds = m_frames.empty() ? 0.0 : m_seconds - frame.seconds();
    m_bytes -= frame.bytes.size();

    const wmc::MediaStreamSample sample = wmc::MediaStreamSample::CreateFromBuffer(bufferOf(frame.bytes), m_position);
    const wf::TimeSpan length = lengthOf(frame);
    sample.Duration(length);
    sample.KeyFrame(true);
    m_position += length;
    return sample;
}

} // namespace lmp::platform::windows
