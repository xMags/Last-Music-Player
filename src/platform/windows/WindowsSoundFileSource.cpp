#include "platform/windows/WindowsSoundFileSource.h"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <optional>
#include <utility>

#pragma warning(push, 0)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.MediaProperties.h>
#include <winrt/Windows.Storage.Streams.h>
#pragma warning(pop)

namespace lmp::platform::windows {

namespace wf = winrt::Windows::Foundation;
namespace wmc = winrt::Windows::Media::Core;
namespace wmm = winrt::Windows::Media::MediaProperties;
namespace wss = winrt::Windows::Storage::Streams;

namespace {

using core::decoding::SoundBlock;
using core::decoding::SoundFile;

constexpr std::uint32_t BitsPerFloat = 32;
constexpr std::chrono::seconds PlayerBuffer{1};

[[nodiscard]] wf::TimeSpan timeSpanOf(double seconds)
{
    return std::chrono::duration_cast<wf::TimeSpan>(std::chrono::duration<double>(seconds));
}

[[nodiscard]] wmm::AudioEncodingProperties propertiesOf(const SoundFile& file)
{
    const auto rate = static_cast<std::uint32_t>(file.sampleRateHz());
    const auto channels = static_cast<std::uint32_t>(file.channels());
    wmm::AudioEncodingProperties properties = wmm::AudioEncodingProperties::CreatePcm(rate, channels, BitsPerFloat);
    properties.Subtype(wmm::MediaEncodingSubtypes::Float());
    return properties;
}

// Decodes for the player, one request at a time.
class Feed {
public:
    explicit Feed(std::unique_ptr<SoundFile> file)
        : m_file(std::move(file))
    {
    }

    void start(const wmc::MediaStreamSourceStartingRequest& request)
    {
        // Without a place it goes on where it was.
        const wf::IReference<wf::TimeSpan> place = request.StartPosition();
        if (!place) {
            return;
        }
        const std::lock_guard<std::mutex> lock(m_mutex);
        const double seconds = std::chrono::duration<double>(place.Value()).count();
        m_canRead = m_file->seek(seconds);
        request.SetActualStartPosition(place.Value());
    }

    // An answer without a sample is the end.
    void answer(const wmc::MediaStreamSourceSampleRequest& request)
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        const std::optional<SoundBlock> block = m_canRead ? m_file->read() : std::nullopt;
        if (block) {
            request.Sample(sampleOf(*block));
        }
    }

private:
    [[nodiscard]] wmc::MediaStreamSample sampleOf(const SoundBlock& block) const
    {
        const auto size = static_cast<std::uint32_t>(block.samples.size() * sizeof(float));
        const wss::Buffer buffer(size);
        std::memcpy(buffer.data(), block.samples.data(), size);
        buffer.Length(size);

        const double frames = static_cast<double>(block.samples.size()) / m_file->channels();
        const wmc::MediaStreamSample sample =
            wmc::MediaStreamSample::CreateFromBuffer(buffer, timeSpanOf(block.startSeconds));
        sample.Duration(timeSpanOf(frames / m_file->sampleRateHz()));
        sample.KeyFrame(true);
        return sample;
    }

    std::mutex m_mutex;
    std::unique_ptr<SoundFile> m_file;
    bool m_canRead = true;
};

} // namespace

wmc::MediaSource makeSoundFileSource(std::unique_ptr<SoundFile> file)
{
    const wmc::MediaStreamSource stream{wmc::AudioStreamDescriptor(propertiesOf(*file))};
    stream.Duration(timeSpanOf(file->durationSeconds()));
    stream.CanSeek(true);
    stream.BufferTime(PlayerBuffer);

    const auto feed = std::make_shared<Feed>(std::move(file));
    stream.Starting([feed](const wmc::MediaStreamSource&, const wmc::MediaStreamSourceStartingEventArgs& args) {
        feed->start(args.Request());
    });
    stream.SampleRequested(
        [feed](const wmc::MediaStreamSource&, const wmc::MediaStreamSourceSampleRequestedEventArgs& args) {
            feed->answer(args.Request());
        });
    return wmc::MediaSource::CreateFromMediaStreamSource(stream);
}

} // namespace lmp::platform::windows
