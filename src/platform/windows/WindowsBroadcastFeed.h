#pragma once

// Internal to the Windows audio player, like WindowsAudioPlayerNative.h.

#include "core/playback/SoundFrameSplitter.h"

#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <memory>

#pragma warning(push, 0)
#include <winrt/Windows.Media.Core.h>
#pragma warning(pop)

class QNetworkReply;

namespace lmp::platform::windows {

class BroadcastQueue;

// Reads a live broadcast and hands it to the system's player frame by frame.
//
// Left to read the address itself, the player fetches in large blocks. A
// broadcast arrives no faster than it plays, so it kept running dry and then
// paused for seconds while a block filled up.
//
// GUI thread; the player takes the frames on threads of its own.
class WindowsBroadcastFeed final : public QObject {
    Q_OBJECT

public:
    explicit WindowsBroadcastFeed(const QUrl& address, QObject* parent = nullptr);
    ~WindowsBroadcastFeed() override;

    WindowsBroadcastFeed(const WindowsBroadcastFeed&) = delete;
    WindowsBroadcastFeed& operator=(const WindowsBroadcastFeed&) = delete;

    [[nodiscard]] bool isReady() const { return m_isReady; }
    // The broadcast stopped, and the player took all that had arrived.
    [[nodiscard]] bool hasPlayedOut() const;
    // What the player opens, once ready.
    [[nodiscard]] winrt::Windows::Media::Core::MediaSource makeSource() const;

signals:
    // Exactly one of these comes, once. After ready, a broadcast that stops
    // plays to the end of what arrived.
    void ready();
    void notUnderstood(); // neither MP3 nor AAC frames
    void failed(const QString& detail);

private:
    void read();
    void take(const QByteArray& arrived);
    void handleFinished();
    void checkProgress();
    void stop();

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QTimer m_progressTimer;
    QElapsedTimer m_opening;
    core::SoundFrameSplitter m_splitter;
    std::shared_ptr<BroadcastQueue> m_queue;
    // What the player was told to expect; without bytes.
    core::SoundFrame m_format;
    qint64 m_bytesRead = 0;
    bool m_isReady = false;
};

} // namespace lmp::platform::windows
