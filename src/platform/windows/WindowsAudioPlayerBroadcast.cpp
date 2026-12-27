// Live broadcasts in the Windows audio player: read by the app itself (see
// WindowsBroadcastFeed) and otherwise played like any other source.

#include "platform/windows/WindowsAudioPlayerNative.h"
#include "platform/windows/WindowsBroadcastFeed.h"

namespace lmp::platform::windows {

quint64 WindowsAudioPlayer::openBroadcast(const QUrl& source, bool autoplay)
{
    const quint64 loadId = beginLoad(autoplay, 0.0);
    const bool isRemote = source.scheme() == u"http" || source.scheme() == u"https";
    if (!m_native->player || !isRemote) {
        openSource(loadId, source, autoplay);
        return loadId;
    }
    // Nothing of the earlier load may start again while this one is read.
    const std::optional<QString> failure = media::runPlayerCall("Clear", [this]() {
        m_native->player.Pause();
        m_native->player.Source(nullptr);
    });
    if (failure) {
        failLater(loadId, ErrorKind::Unknown, *failure);
        return loadId;
    }

    // Closed when another load begins, so none of this comes too late.
    m_native->broadcast = std::make_unique<WindowsBroadcastFeed>(source);
    WindowsBroadcastFeed* feed = m_native->broadcast.get();
    connect(feed, &WindowsBroadcastFeed::ready, this, [this, loadId, feed]() {
        const std::optional<QString> openFailure = media::runPlayerCall(
            "Open broadcast", [this, loadId, feed]() { m_native->use(loadId, feed->makeSource(), m_wantsPlay); });
        if (openFailure) {
            fail(ErrorKind::SourceNotSupported, *openFailure);
        }
    });
    connect(feed, &WindowsBroadcastFeed::notUnderstood, this, [this, loadId, source]() {
        closeBroadcast();
        openSource(loadId, source, m_wantsPlay);
    });
    connect(feed, &WindowsBroadcastFeed::failed, this,
            [this](const QString& detail) { fail(ErrorKind::Network, detail); });
    return loadId;
}

bool WindowsAudioPlayer::isReadingBroadcast() const
{
    return m_native->broadcast && !m_native->broadcast->isReady();
}

bool WindowsAudioPlayer::hasPlayedOutBroadcast() const
{
    return m_native->broadcast && m_native->broadcast->hasPlayedOut();
}

void WindowsAudioPlayer::closeBroadcast()
{
    if (!m_native->broadcast) {
        return;
    }
    // It may be the one calling.
    m_native->broadcast->disconnect(this);
    m_native->broadcast.release()->deleteLater();
}

} // namespace lmp::platform::windows
