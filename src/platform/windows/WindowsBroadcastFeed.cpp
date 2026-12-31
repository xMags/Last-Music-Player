#include "platform/windows/WindowsBroadcastFeed.h"

#include "platform/windows/WindowsBroadcastQueue.h"

#include <chrono>
#include <utility>

#pragma warning(push, 0)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.MediaProperties.h>
#pragma warning(pop)

namespace lmp::platform::windows {

namespace wmc = winrt::Windows::Media::Core;
namespace wmm = winrt::Windows::Media::MediaProperties;

namespace {

using namespace std::chrono_literals;

// Played only once this much is there, so a slow first second is not heard.
constexpr double StartSeconds = 2.0;
constexpr std::chrono::seconds PlayerBuffer{2};
// More is left waiting at the station, for example while paused.
constexpr double MostSecondsAhead = 90.0;

// By then a stream of frames has shown some.
constexpr qint64 BytesToUnderstand = 64 * 1024;
constexpr std::chrono::milliseconds OpeningTimeout = 20s;
// Silent for this long, it is not coming back by itself.
constexpr std::chrono::milliseconds SilenceTimeout = 15s;
constexpr std::chrono::milliseconds ProgressInterval = 500ms;

[[nodiscard]] wmm::AudioEncodingProperties propertiesOf(const core::SoundFrame& format, int bitsPerSecond)
{
    const auto rate = static_cast<std::uint32_t>(format.sampleRateHz);
    const auto channels = static_cast<std::uint32_t>(format.channels);
    const auto bitrate = static_cast<std::uint32_t>(bitsPerSecond);
    return format.codec == AudioCodec::Mp3 ? wmm::AudioEncodingProperties::CreateMp3(rate, channels, bitrate)
                                           : wmm::AudioEncodingProperties::CreateAacAdts(rate, channels, bitrate);
}

} // namespace

WindowsBroadcastFeed::WindowsBroadcastFeed(const QUrl& address, core::net::AddressCheck mayOpen, QObject* parent)
    : QObject(parent)
    , m_reader(std::make_unique<core::broadcast::BroadcastReader>(address, std::move(mayOpen)))
    , m_queue(std::make_shared<BroadcastQueue>())
{
    connect(m_reader.get(), &core::broadcast::BroadcastReader::arrived, this, &WindowsBroadcastFeed::read);
    connect(m_reader.get(), &core::broadcast::BroadcastReader::finished, this, &WindowsBroadcastFeed::handleFinished);

    m_opening.start();
    m_progressTimer.setInterval(ProgressInterval);
    connect(&m_progressTimer, &QTimer::timeout, this, &WindowsBroadcastFeed::checkProgress);
    m_progressTimer.start();
}

WindowsBroadcastFeed::~WindowsBroadcastFeed()
{
    stop();
}

bool WindowsBroadcastFeed::hasPlayedOut() const
{
    return !m_reader && m_queue->seconds() <= 0.0;
}

wmc::MediaSource WindowsBroadcastFeed::makeSource() const
{
    const wmc::AudioStreamDescriptor sound(propertiesOf(m_format, m_queue->bitsPerSecond()));
    const wmc::MediaStreamSource stream(sound);
    stream.IsLive(true);
    stream.CanSeek(false);
    stream.BufferTime(PlayerBuffer);
    stream.SampleRequested(
        [queue = m_queue](const wmc::MediaStreamSource&, const wmc::MediaStreamSourceSampleRequestedEventArgs& args) {
            queue->answer(args.Request());
        });
    return wmc::MediaSource::CreateFromMediaStreamSource(stream);
}

void WindowsBroadcastFeed::read()
{
    // The timer comes back for what is left.
    if (m_reader && m_queue->seconds() < MostSecondsAhead) {
        const QByteArray arrived = m_reader->take();
        announce(m_reader->songTitle());
        take(arrived);
    }
}

void WindowsBroadcastFeed::announce(const QString& songTitle)
{
    if (songTitle == m_songTitle) {
        return;
    }
    m_songTitle = songTitle;
    // The first one belongs to what is heard first, however much came with it.
    const std::chrono::duration<double> waiting(m_isReady ? m_queue->seconds() : 0.0);
    QTimer::singleShot(std::chrono::duration_cast<std::chrono::milliseconds>(waiting), this,
                       [this, songTitle]() { emit songTitleChanged(songTitle); });
}

void WindowsBroadcastFeed::take(const QByteArray& arrived)
{
    m_bytesRead += arrived.size();
    QList<core::SoundFrame> frames = m_splitter.split(arrived);
    for (core::SoundFrame& frame : frames) {
        if (!frame.soundsLike(m_format)) {
            if (m_isReady) {
                stop(); // the player has to open it anew for another format
                return;
            }
            beginWith(frame);
        }
        m_queue->add(std::move(frame));
    }

    if (m_isReady) {
        return;
    }
    if (m_queue->seconds() >= StartSeconds) {
        m_isReady = true;
        emit ready();
    } else if (m_format.codec == AudioCodec::Unknown && m_bytesRead >= BytesToUnderstand) {
        stop();
        emit notUnderstood(QStringLiteral("the station sends neither MP3 nor AAC"));
    }
}

// The player knows of nothing yet, so what came before in another format, such
// as an advert, is left out.
void WindowsBroadcastFeed::beginWith(const core::SoundFrame& frame)
{
    m_queue = std::make_shared<BroadcastQueue>();
    m_format = frame;
    m_format.bytes.clear();
}

void WindowsBroadcastFeed::handleFinished(core::broadcast::BroadcastEnding ending, const QString& detail)
{
    take(m_reader->take());
    const bool wasOpening = !m_isReady && m_reader;
    stop();
    if (!wasOpening) {
        return;
    }
    if (ending == core::broadcast::BroadcastEnding::Failed) {
        emit failed(detail);
    } else {
        emit notUnderstood(detail);
    }
}

void WindowsBroadcastFeed::checkProgress()
{
    read();
    if (!m_reader) {
        return;
    }
    if (m_isReady && m_queue->silence() >= SilenceTimeout) {
        stop();
    } else if (!m_isReady && m_opening.durationElapsed() >= OpeningTimeout) {
        stop();
        emit failed(QStringLiteral("the station sent too little"));
    }
}

void WindowsBroadcastFeed::stop()
{
    m_progressTimer.stop();
    if (m_reader) {
        // It may be the one calling.
        m_reader->disconnect(this);
        m_reader.release()->deleteLater();
    }
    m_queue->end();
}

} // namespace lmp::platform::windows
