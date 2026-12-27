#include "platform/windows/WindowsBroadcastFeed.h"

#include "platform/windows/WindowsBroadcastQueue.h"

#include <QNetworkReply>
#include <QNetworkRequest>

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
constexpr qint64 NetworkBufferBytes = 256 * 1024;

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

WindowsBroadcastFeed::WindowsBroadcastFeed(const QUrl& address, QObject* parent)
    : QObject(parent)
    , m_queue(std::make_shared<BroadcastQueue>())
{
    m_reply = m_network.get(QNetworkRequest(address));
    m_reply->setReadBufferSize(NetworkBufferBytes);
    connect(m_reply, &QNetworkReply::readyRead, this, &WindowsBroadcastFeed::read);
    connect(m_reply, &QNetworkReply::finished, this, &WindowsBroadcastFeed::handleFinished);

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
    return !m_reply && m_queue->seconds() <= 0.0;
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
    if (m_reply && m_queue->seconds() < MostSecondsAhead) {
        take(m_reply->readAll());
    }
}

void WindowsBroadcastFeed::take(const QByteArray& arrived)
{
    m_bytesRead += arrived.size();
    QList<core::SoundFrame> frames = m_splitter.split(arrived);
    if (m_format.codec == AudioCodec::Unknown && !frames.isEmpty()) {
        m_format = frames.first();
        m_format.bytes.clear();
    }
    for (core::SoundFrame& frame : frames) {
        if (!frame.soundsLike(m_format)) {
            stop(); // the player has to open it anew for another format
            return;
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
        emit notUnderstood();
    }
}

void WindowsBroadcastFeed::handleFinished()
{
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool wasRefused = m_reply->error() != QNetworkReply::NoError;
    if (!wasRefused) {
        take(m_reply->readAll());
    }
    const bool wasOpening = !m_isReady && m_reply;
    stop();
    if (!wasOpening) {
        return;
    }
    if (wasRefused) {
        emit failed(QStringLiteral("the station answered %1").arg(status));
    } else {
        emit notUnderstood();
    }
}

void WindowsBroadcastFeed::checkProgress()
{
    read();
    if (!m_reply) {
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
    if (m_reply) {
        QNetworkReply* reply = m_reply;
        m_reply = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    m_queue->end();
}

} // namespace lmp::platform::windows
