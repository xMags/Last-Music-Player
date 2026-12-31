#pragma once

// Internal to the Windows audio player, like WindowsAudioPlayerNative.h.

#include "core/broadcast/BroadcastReader.h"
#include "core/net/PublicAddress.h"
#include "core/playback/SoundFrameSplitter.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QUrl>

#include <memory>

#pragma warning(push, 0)
#include <winrt/Windows.Media.Core.h>
#pragma warning(pop)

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
    WindowsBroadcastFeed(const QUrl& address, core::net::AddressCheck mayOpen, QObject* parent = nullptr);
    ~WindowsBroadcastFeed() override;

    WindowsBroadcastFeed(const WindowsBroadcastFeed&) = delete;
    WindowsBroadcastFeed& operator=(const WindowsBroadcastFeed&) = delete;

    [[nodiscard]] bool isReady() const { return m_isReady; }
    // The broadcast stopped, and the player took all that had arrived.
    [[nodiscard]] bool hasPlayedOut() const;
    // What the player opens, once ready.
    [[nodiscard]] winrt::Windows::Media::Core::MediaSource makeSource() const;

signals:
    // The song the station names, once what arrived before it has played.
    void songTitleChanged(const QString& title);

    // Exactly one of these comes, once. After ready, a broadcast that stops
    // plays to the end of what arrived.
    void ready();
    void notUnderstood(const QString& detail); // neither MP3 nor AAC frames
    void failed(const QString& detail);

private:
    void read();
    void take(const QByteArray& arrived);
    void beginWith(const core::SoundFrame& frame);
    void announce(const QString& songTitle);
    void handleFinished(core::broadcast::BroadcastEnding ending, const QString& detail);
    void checkProgress();
    void stop();

    // Gone once nothing more is to come.
    std::unique_ptr<core::broadcast::BroadcastReader> m_reader;
    QTimer m_progressTimer;
    QElapsedTimer m_opening;
    core::SoundFrameSplitter m_splitter;
    std::shared_ptr<BroadcastQueue> m_queue;
    // What the player was told to expect; without bytes.
    core::SoundFrame m_format;
    qint64 m_bytesRead = 0;
    QString m_songTitle;
    bool m_isReady = false;
};

} // namespace lmp::platform::windows
