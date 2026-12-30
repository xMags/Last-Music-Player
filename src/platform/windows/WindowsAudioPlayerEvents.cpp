// Creation, destruction and event wiring of the Windows audio player, and the
// media helpers its commands share. The commands and the state they drive
// are in WindowsAudioPlayer.cpp.

#include "platform/windows/WindowsAudioPlayerNative.h"
#include "platform/windows/WindowsBroadcastFeed.h"

#include <QDir>
#include <QLatin1StringView>
#include <QMetaObject>
#include <QUrl>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <string_view>

#include <cwctype>
#include <string>

#include <windows.h>
#include <audioclient.h>
#include <mferror.h>

namespace lmp::platform::windows {

namespace {

namespace wf = winrt::Windows::Foundation;
namespace wmc = winrt::Windows::Media::Core;
namespace wmp = winrt::Windows::Media::Playback;

// The media source behind the player's current source: the playback item's
// source (see openSource), or a bare source.
[[nodiscard]] wmc::MediaSource sourceOf(const wmp::MediaPlayer& player)
{
    const wf::IInspectable current = player.Source();
    if (const wmp::MediaPlaybackItem item = current.try_as<wmp::MediaPlaybackItem>()) {
        return item.Source();
    }
    return current.try_as<wmc::MediaSource>();
}

// The load id stored on the player's current source, or 0 when it has none.
// Called on the player's event threads; the player is free-threaded.
[[nodiscard]] quint64 loadIdOf(const wmp::MediaPlayer& player) noexcept
{
    try {
        const wmc::MediaSource source = sourceOf(player);
        if (!source) {
            return 0;
        }
        const wf::IInspectable value = source.CustomProperties().TryLookup(media::LoadIdProperty);
        return winrt::unbox_value_or<std::uint64_t>(value, 0);
    } catch (...) {
        return 0;
    }
}

// The system reports a missing, busy or vanished output device through the
// extended code; the player's own error then says little more than "unknown".
[[nodiscard]] bool isOutputDeviceFailure(HRESULT code) noexcept
{
    switch (code) {
    case MF_E_NO_AUDIO_PLAYBACK_DEVICE:
    case MF_E_AUDIO_PLAYBACK_DEVICE_IN_USE:
    case MF_E_AUDIO_PLAYBACK_DEVICE_INVALIDATED:
    case AUDCLNT_E_DEVICE_INVALIDATED:
    case AUDCLNT_E_DEVICE_IN_USE:
    case AUDCLNT_E_ENDPOINT_CREATE_FAILED:
    case AUDCLNT_E_SERVICE_NOT_RUNNING:
        return true;
    default:
        return false;
    }
}

// The codec a track's encoding subtype names. Formats with a registered name
// report it ("AAC", "MP3", "FLAC"); others report their format GUID, as FLAC
// and ALAC in MP4 do: the fLaC and alac four-character codes, and the
// WAVE_FORMAT_FLAC and WAVE_FORMAT_ALAC tags.
[[nodiscard]] AudioCodec codecFromSubtype(std::wstring_view subtype) noexcept
{
    std::wstring upper(subtype);
    for (wchar_t& c : upper) {
        c = static_cast<wchar_t>(std::towupper(c));
    }
    const auto is = [&upper](std::wstring_view name) { return upper == name; };
    if (is(L"AAC") || is(L"AACADTS") || is(L"HEAAC")) return AudioCodec::Aac;
    if (is(L"MP3") || is(L"MPEG")) return AudioCodec::Mp3;
    if (is(L"FLAC") || is(L"{664C6143-767A-494D-B478-F29D25DC9037}")
        || is(L"{0000F1AC-0000-0010-8000-00AA00389B71}")) {
        return AudioCodec::Flac;
    }
    if (is(L"ALAC") || is(L"{616C6163-767A-494D-B478-F29D25DC9037}")
        || is(L"{63616C61-767A-494D-B478-F29D25DC9037}")
        || is(L"{00006C61-0000-0010-8000-00AA00389B71}")) {
        return AudioCodec::Alac;
    }
    if (is(L"PCM") || is(L"FLOAT")) return AudioCodec::Pcm;
    if (is(L"OPUS")) return AudioCodec::Opus;
    if (is(L"VORBIS")) return AudioCodec::Vorbis;
    return upper.empty() ? AudioCodec::Unknown : AudioCodec::Other;
}

[[nodiscard]] int clampedInt(quint32 value) noexcept
{
    return value > 0x7fffffffU ? 0x7fffffff : static_cast<int>(value);
}

[[nodiscard]] IAudioPlayer::ErrorKind classifyFailure(wmp::MediaPlayerError error,
                                                      HRESULT extendedCode) noexcept
{
    if (isOutputDeviceFailure(extendedCode)) {
        return IAudioPlayer::ErrorKind::OutputDevice;
    }
    switch (error) {
    case wmp::MediaPlayerError::Aborted: return IAudioPlayer::ErrorKind::Aborted;
    case wmp::MediaPlayerError::NetworkError: return IAudioPlayer::ErrorKind::Network;
    case wmp::MediaPlayerError::DecodingError: return IAudioPlayer::ErrorKind::Decode;
    case wmp::MediaPlayerError::SourceNotSupported: return IAudioPlayer::ErrorKind::SourceNotSupported;
    case wmp::MediaPlayerError::Unknown: break;
    }
    return IAudioPlayer::ErrorKind::Unknown;
}

// Posts `action` to the owner's thread. The lock only spans the post itself,
// which queues an event and calls no other code. A posted event that has not
// run when the owner is destroyed is discarded with it.
template <typename Action>
void postToOwner(const std::shared_ptr<AudioPlayerEventBridge>& bridge, Action action)
{
    const std::lock_guard<std::mutex> lock(bridge->mutex);
    WindowsAudioPlayer* owner = bridge->owner;
    if (owner == nullptr) {
        return;
    }
    // Fails only when the owner's thread has no event loop, in which case
    // there is nobody to tell.
    const bool posted = QMetaObject::invokeMethod(
        owner, [owner, action = std::move(action)]() { action(*owner); }, Qt::QueuedConnection);
    static_cast<void>(posted);
}

} // namespace

namespace media {

double toSeconds(wf::TimeSpan span) noexcept
{
    const double seconds = std::chrono::duration<double>(span).count();
    return std::isfinite(seconds) && seconds > 0.0 ? seconds : 0.0;
}

wf::TimeSpan toTimeSpan(double seconds)
{
    return std::chrono::duration_cast<wf::TimeSpan>(std::chrono::duration<double>(seconds));
}

double durationOf(const wmp::MediaPlaybackSession& session) noexcept
{
    try {
        return toSeconds(session.NaturalDuration());
    } catch (...) {
        return 0.0;
    }
}

double positionOf(const wmp::MediaPlaybackSession& session) noexcept
{
    try {
        return toSeconds(session.Position());
    } catch (...) {
        return 0.0;
    }
}

// The address the player is given: local files as file addresses, remote
// sources as they are. Anything else is refused.
std::optional<AudioFormat> formatOf(const wmp::MediaPlayer& player, quint64 loadId) noexcept
{
    try {
        const wmp::MediaPlaybackItem item = player.Source().try_as<wmp::MediaPlaybackItem>();
        if (!item || loadIdOf(player) != loadId) {
            return std::nullopt;
        }
        const wmp::MediaPlaybackAudioTrackList tracks = item.AudioTracks();
        if (tracks.Size() == 0) {
            return std::nullopt;
        }
        const std::int32_t selected = tracks.SelectedIndex();
        const std::uint32_t index =
            selected >= 0 && static_cast<std::uint32_t>(selected) < tracks.Size() ? static_cast<std::uint32_t>(selected) : 0U;
        const winrt::Windows::Media::MediaProperties::AudioEncodingProperties properties =
            tracks.GetAt(index).GetEncodingProperties();
        AudioFormat format;
        format.codec = codecFromSubtype(properties.Subtype());
        format.bitsPerSample = clampedInt(properties.BitsPerSample());
        format.sampleRateHz = clampedInt(properties.SampleRate());
        format.channels = clampedInt(properties.ChannelCount());
        format.bitrate = clampedInt(properties.Bitrate());
        return format;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<QString> playerAddress(const QUrl& source)
{
    if (!source.isValid()) {
        return std::nullopt;
    }
    if (source.isLocalFile()) {
        const QString path = QDir::fromNativeSeparators(source.toLocalFile());
        if (path.isEmpty()) {
            return std::nullopt;
        }
        // The player reads a percent-encoded file address byte by byte, not as
        // UTF-8: "Let%E2%80%99s" names a file that does not exist
        // (0x80070002), so any name with a character outside ASCII failed.
        // It takes the characters as they are; only "%" and "#" are encoded,
        // which it would otherwise read as an escape and as a fragment.
        QString escaped = path;
        escaped.replace(QLatin1Char('%'), QLatin1StringView("%25"));
        escaped.replace(QLatin1Char('#'), QLatin1StringView("%23"));
        // A share path ("//server/share/...") names its host after "file:".
        return escaped.startsWith(QLatin1StringView("//")) ? QStringLiteral("file:") + escaped
                                                            : QStringLiteral("file:///") + escaped;
    }
    const QString scheme = source.scheme().toLower();
    if ((scheme != u"http" && scheme != u"https") || source.host().isEmpty()) {
        return std::nullopt;
    }
    return source.toString(QUrl::FullyEncoded);
}

QString describeFailure(const char* call, winrt::hresult code)
{
    return QStringLiteral("%1 failed with result 0x%2")
        .arg(QLatin1StringView(call))
        .arg(static_cast<quint32>(code.value), 8, 16, QLatin1Char('0'));
}

} // namespace media

WindowsAudioPlayer::Native::Native() = default;

WindowsAudioPlayer::Native::~Native()
{
    {
        const std::lock_guard<std::mutex> lock(bridge->mutex);
        bridge->owner = nullptr;
    }
    // Revoked before the player goes, so no new event reaches the bridge.
    opened.revoke();
    ended.revoke();
    failed.revoke();
    sessionState.revoke();
    sessionDuration.revoke();
    if (!player) {
        return;
    }
    // Shutting down: a player that fails to close has nobody left to tell.
    const std::optional<QString> closeFailure = media::runPlayerCall("Close", [this]() {
        player.Pause();
        player.Source(nullptr);
        player.Close();
    });
    static_cast<void>(closeFailure);
}

WindowsAudioPlayer::WindowsAudioPlayer(QObject* parent)
    : IAudioPlayer(parent), m_native(std::make_unique<Native>())
{
    m_positionTimer.setInterval(media::PositionInterval);
    connect(&m_positionTimer, &QTimer::timeout, this, &WindowsAudioPlayer::reportPosition);

    const std::optional<QString> failure = media::runPlayerCall("MediaPlayer", [this]() {
        wmp::MediaPlayer player;
        // The app drives playback itself and owns the window's media
        // session; the player's own command handling would add a second one.
        player.CommandManager().IsEnabled(false);
        // Playback starts only when asked for (open with autoplay, or play).
        player.AutoPlay(false);
        player.AudioDeviceType(wmp::MediaPlayerAudioDeviceType::Multimedia);
        m_native->session = player.PlaybackSession();
        m_native->player = std::move(player);
    });
    if (failure) {
        // Without a player every open reports an error; see openSource().
        m_native->player = nullptr;
        m_native->session = nullptr;
        return;
    }
    m_native->bridge->owner = this;
    connectPlayerEvents();
}

WindowsAudioPlayer::~WindowsAudioPlayer() = default;

void WindowsAudioPlayer::connectPlayerEvents()
{
    Native& native = *m_native;
    const std::shared_ptr<AudioPlayerEventBridge> bridge = native.bridge;

    // Every handler runs on a player thread. It reads what it needs there,
    // tagged with the load id of the source it is about, and hands over.
    native.opened = native.player.MediaOpened(
        winrt::auto_revoke, [bridge](const wmp::MediaPlayer& sender, const wf::IInspectable&) {
            const quint64 loadId = loadIdOf(sender);
            const double duration = media::durationOf(sender.PlaybackSession());
            postToOwner(bridge, [loadId, duration](WindowsAudioPlayer& owner) {
                owner.handleOpened(loadId, duration);
            });
        });
    native.ended = native.player.MediaEnded(
        winrt::auto_revoke, [bridge](const wmp::MediaPlayer& sender, const wf::IInspectable&) {
            const quint64 loadId = loadIdOf(sender);
            const double duration = media::durationOf(sender.PlaybackSession());
            postToOwner(bridge, [loadId, duration](WindowsAudioPlayer& owner) {
                owner.handleEnded(loadId, duration);
            });
        });
    native.failed = native.player.MediaFailed(
        winrt::auto_revoke,
        [bridge](const wmp::MediaPlayer& sender, const wmp::MediaPlayerFailedEventArgs& args) {
            const quint64 loadId = loadIdOf(sender);
            const wmp::MediaPlayerError error = args.Error();
            const HRESULT extended = args.ExtendedErrorCode().value;
            const ErrorKind kind = classifyFailure(error, extended);
            const QString detail = QStringLiteral("player error %1, result 0x%2")
                                       .arg(static_cast<int>(error))
                                       .arg(static_cast<quint32>(extended), 8, 16, QLatin1Char('0'));
            postToOwner(bridge, [loadId, kind, detail](WindowsAudioPlayer& owner) {
                owner.handleFailed(loadId, kind, detail);
            });
        });
    native.sessionState = native.session.PlaybackStateChanged(
        winrt::auto_revoke,
        [bridge](const wmp::MediaPlaybackSession& sender, const wf::IInspectable&) {
            const quint64 loadId = loadIdOf(sender.MediaPlayer());
            const double position = media::positionOf(sender);
            SessionState state = SessionState::None;
            switch (sender.PlaybackState()) {
            case wmp::MediaPlaybackState::Opening: state = SessionState::Opening; break;
            case wmp::MediaPlaybackState::Buffering: state = SessionState::Buffering; break;
            case wmp::MediaPlaybackState::Playing: state = SessionState::Playing; break;
            case wmp::MediaPlaybackState::Paused: state = SessionState::Paused; break;
            case wmp::MediaPlaybackState::None: break;
            }
            postToOwner(bridge, [loadId, state, position](WindowsAudioPlayer& owner) {
                owner.handleSessionState(loadId, state, position);
            });
        });
    native.sessionDuration = native.session.NaturalDurationChanged(
        winrt::auto_revoke,
        [bridge](const wmp::MediaPlaybackSession& sender, const wf::IInspectable&) {
            const quint64 loadId = loadIdOf(sender.MediaPlayer());
            const double duration = media::durationOf(sender);
            postToOwner(bridge, [loadId, duration](WindowsAudioPlayer& owner) {
                owner.handleDuration(loadId, duration);
            });
        });
}

} // namespace lmp::platform::windows
