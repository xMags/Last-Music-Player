#include "ui/player/PlayerBarViewModel.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/model/DisplayTitle.h"

#include "core/app/AppIdentity.h"
#include "core/connect/ConnectSync.h"
#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/net/RemoteUrlPolicy.h"
#include "core/playback/AudioQuality.h"
#include "core/playback/PlayerController.h"
#include "core/playback/QueueTrackIdentity.h"
#include "core/text/StoredTexts.h"
#include "ui/player/CoverSource.h"
#include "ui/tracks/TrackMenuController.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <optional>

namespace lmp::ui {

namespace {

using State = core::PlayerController::State;

} // namespace

PlayerBarViewModel::PlayerBarViewModel(core::PlayerController& player, core::connect::ConnectSync* link,
                                       core::TrackActions* actions, QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_actions(actions)
    , m_connect(link)
    , m_sleepTimer(player.sleepTimer(), *this)
{
    connect(this, &PlayerBarViewModel::trackChanged, this, &PlayerBarViewModel::heartChanged);
    connect(this, &PlayerBarViewModel::stateChanged, this, &PlayerBarViewModel::heartChanged);
    // A like or unlike anywhere (a list's heart, a menu, a sync) moves this heart too.
    if (m_actions != nullptr) {
        connect(m_actions, &core::TrackActions::likedChanged, this, &PlayerBarViewModel::refreshLiked);
    }
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, &PlayerBarViewModel::onTrackChanged);
    connect(&m_player, &core::PlayerController::trackDetailsChanged, this, &PlayerBarViewModel::onTrackChanged);
    connect(&m_player, &core::PlayerController::stateChanged, this, &PlayerBarViewModel::stateChanged);
    connect(&m_player, &core::PlayerController::waitingForSoundChanged, this, &PlayerBarViewModel::stateChanged);
    connect(&m_player, &core::PlayerController::shuffleChanged, this, &PlayerBarViewModel::stateChanged);
    connect(&m_player, &core::PlayerController::repeatModeChanged, this, &PlayerBarViewModel::stateChanged);
    connect(&m_player, &core::PlayerController::positionChanged, this, &PlayerBarViewModel::positionChanged);
    connect(&m_player, &core::PlayerController::durationChanged, this, &PlayerBarViewModel::positionChanged);
    connect(&m_player, &core::PlayerController::volumeChanged, this, &PlayerBarViewModel::volumeChanged);
    connect(&m_player, &core::PlayerController::mutedChanged, this, &PlayerBarViewModel::volumeChanged);
    connect(&m_player, &core::PlayerController::audioFormatChanged, this, &PlayerBarViewModel::qualityChanged);
    if (m_connect != nullptr) {
        connect(m_connect, &core::connect::ConnectSync::remoteChanged, this, [this]() {
            onTrackChanged();
            emit stateChanged();
            emit positionChanged();
            emit volumeChanged();
            emit qualityChanged();
        });
        connect(m_connect, &core::connect::ConnectSync::remotePositionChanged, this,
                &PlayerBarViewModel::positionChanged);
    }

    if (const core::Track* track = shownTrack()) {
        m_shownIdentity = core::queueTrackIdentity(*track);
        m_artworkUrl = CoverSource::forTrack(*track).displayUrl();
        m_artworkId = CoverSource::placeholderIdFor(*track);
        m_liked = likedNow(track);
    }
    m_shownTitle = displayTitle();
    m_shownArtist = displayArtist();
}

void PlayerBarViewModel::onTrackChanged()
{
    // The controller already holds the new song; what was shown is kept here.
    const QString previousTitle = m_shownTitle;
    const QString previousArtist = m_shownArtist;
    m_shownTitle = displayTitle();
    m_shownArtist = displayArtist();
    const core::Track* track = shownTrack();
    const QString identity = track ? core::queueTrackIdentity(*track) : QString();
    const bool liked = likedNow(track);
    // Only a new song moves; a redraw of the same one (or the launch
    // restore, which opens nothing) does not.
    const bool newSong = track && identity != m_shownIdentity && (remote() || m_player.state() != State::Idle);

    m_shownIdentity = identity;
    if (newSong) {
        m_previousTitle = previousTitle;
        m_previousArtist = previousArtist;
    }
    m_artworkUrl = track ? CoverSource::forTrack(*track).displayUrl() : QUrl();
    m_artworkId = track ? CoverSource::placeholderIdFor(*track) : QString();
    const bool likedMoved = liked != m_liked;
    m_liked = liked;
    emit trackChanged();
    if (likedMoved) {
        emit stateChanged();
    }
    if (newSong) {
        emit songChanged();
    }
}

const core::Track* PlayerBarViewModel::shownTrack() const
{
    if (remote()) {
        const std::optional<core::Track>& track = m_connect->remote().track;
        return track ? &*track : nullptr;
    }
    const std::optional<core::Track>& track = m_player.currentTrack();
    return track ? &*track : nullptr;
}

QList<core::Track> PlayerBarViewModel::startedAmong() const
{
    if (!remote()) {
        return m_player.queue().state().contextQueue;
    }
    const core::connect::ConnectSync::RemoteView& view = m_connect->remote();
    return view.track ? view.previous + QList<core::Track>{*view.track} + view.upcoming : QList<core::Track>();
}

const std::optional<platform::AudioFormat>& PlayerBarViewModel::shownFormat() const
{
    return remote() ? m_connect->remote().lossless : m_player.audioFormat();
}

QString PlayerBarViewModel::quality() const
{
    const std::optional<platform::AudioFormat>& format = shownFormat();
    if (!format || episode()) {
        return {};
    }
    switch (core::audioQualityOf(*format)) {
    case core::AudioQuality::Lossless: return tr("Lossless");
    case core::AudioQuality::HiResLossless: return tr("Hi-Res Lossless");
    case core::AudioQuality::Standard: break;
    }
    return {};
}

QString PlayerBarViewModel::qualityDetail() const
{
    if (quality().isEmpty()) {
        return {};
    }
    return core::audioFormatSummary(*shownFormat());
}

QString PlayerBarViewModel::qualityMeaning() const
{
    if (quality().isEmpty()) {
        return {};
    }
    return core::audioQualityOf(*shownFormat()) == core::AudioQuality::HiResLossless
        ? tr("Nothing is left out of the original, and it holds more detail than a CD.")
        : tr("Nothing is left out of the original, so it sounds as good as a CD.");
}

bool PlayerBarViewModel::remote() const
{
    return m_connect != nullptr && m_connect->isRemote();
}

QString PlayerBarViewModel::playingOn() const
{
    return remote() ? m_connect->remote().deviceLabel : QString();
}

bool PlayerBarViewModel::hasTrack() const
{
    return shownTrack() != nullptr;
}

QString PlayerBarViewModel::title() const
{
    // Cleaned for display (core::displayTitle), as every surface shows it.
    const core::Track* track = shownTrack();
    return track ? core::displayTitle(track->title) : QString();
}

QString PlayerBarViewModel::artist() const
{
    const core::Track* track = shownTrack();
    return track ? core::text::shownText(track->artist) : QString();
}

QString PlayerBarViewModel::displayTitle() const
{
    return hasTrack() ? title() : tr("Search for something");
}

QString PlayerBarViewModel::displayArtist() const
{
    return hasTrack() ? artist() : core::AppIdentity::displayName();
}

bool PlayerBarViewModel::playing() const
{
    if (remote()) {
        return m_connect->remote().playing;
    }
    return m_player.playingOrStarting();
}

bool PlayerBarViewModel::waiting() const
{
    return !remote() && m_player.waitingForSound();
}

bool PlayerBarViewModel::shuffle() const
{
    if (remote()) {
        return m_connect->remote().shuffle;
    }
    return m_player.shuffle() == core::Shuffle::On;
}

int PlayerBarViewModel::repeatMode() const
{
    if (remote()) {
        return m_connect->remote().repeatMode;
    }
    return static_cast<int>(m_player.repeatMode());
}

qreal PlayerBarViewModel::elapsedSeconds() const
{
    const double seconds = remote() ? m_connect->remotePosition() : m_player.positionSeconds();
    return std::isfinite(seconds) ? std::max(0.0, seconds) : 0.0;
}

qreal PlayerBarViewModel::totalSeconds() const
{
    const double seconds = remote() ? m_connect->remote().durationSeconds : m_player.durationSeconds();
    return std::isfinite(seconds) ? std::max(0.0, seconds) : 0.0;
}

QString PlayerBarViewModel::totalText() const
{
    return live() ? tr("Live") : core::songLengthText(totalSeconds());
}

qreal PlayerBarViewModel::progress() const
{
    const qreal total = totalSeconds();
    return total > 0 ? std::clamp<qreal>(elapsedSeconds() / total, 0, 1) : 0;
}

int PlayerBarViewModel::volume() const
{
    if (remote()) {
        return std::clamp(m_connect->remote().volume, 0, 100);
    }
    return qRound(std::clamp(m_player.volume(), 0.0, 1.0) * 100);
}

bool PlayerBarViewModel::muted() const
{
    return !remote() && m_player.muted();
}

qreal PlayerBarViewModel::volumeRatio() const
{
    return muted() ? 0.0 : volume() / 100.0;
}

void PlayerBarViewModel::togglePlay()
{
    if (remote()) {
        m_connect->remoteTogglePlay();
        return;
    }
    m_player.togglePlay();
}

void PlayerBarViewModel::previous()
{
    if (remote()) {
        m_connect->remotePrevious();
        return;
    }
    m_player.previous();
}

void PlayerBarViewModel::next()
{
    if (remote()) {
        m_connect->remoteNext();
        return;
    }
    m_player.next();
}

void PlayerBarViewModel::toggleShuffle()
{
    if (remote()) {
        m_connect->remoteSetShuffle(!shuffle());
        return;
    }
    m_player.setShuffle(shuffle() ? core::Shuffle::Off : core::Shuffle::On);
}

void PlayerBarViewModel::cycleRepeat()
{
    if (remote()) {
        m_connect->remoteSetRepeatMode((repeatMode() + 1) % 3);
        return;
    }
    m_player.setRepeatMode(static_cast<core::RepeatMode>((repeatMode() + 1) % 3));
}

bool PlayerBarViewModel::live() const
{
    const core::Track* track = shownTrack();
    return track != nullptr && core::addon::isStation(*track);
}

bool PlayerBarViewModel::episode() const
{
    const core::Track* track = shownTrack();
    return track != nullptr && core::addon::isEpisode(*track);
}

bool PlayerBarViewModel::likeable() const
{
    const core::Track* track = shownTrack();
    return track == nullptr || !core::catalog::isServiceEpisode(*track);
}

bool PlayerBarViewModel::shareable() const
{
    const core::Track* track = shownTrack();
    return track == nullptr || !core::addon::isBroadcast(*track);
}

QString PlayerBarViewModel::likeText() const
{
    if (live()) {
        return m_liked ? tr("Remove from your stations") : tr("Save to your stations");
    }
    return m_liked ? tr("Remove from Liked Songs") : tr("Add to Liked Songs");
}

QString PlayerBarViewModel::downloadAddress() const
{
    const core::Track* track = shownTrack();
    if (track == nullptr) {
        return {};
    }
    return core::net::isHttpUrl(track->sourceUrl) ? track->sourceUrl : QString();
}

void PlayerBarViewModel::refreshLiked()
{
    const bool liked = likedNow(shownTrack());
    if (liked != m_liked) {
        m_liked = liked;
        emit stateChanged();
    }
}

bool PlayerBarViewModel::likedNow(const core::Track* track) const
{
    if (track == nullptr) {
        return false;
    }
    // Likes belong to the account, so another device's song is looked up
    // here too: the devices do not send whether a song is liked.
    if (m_actions == nullptr) {
        return track->liked;
    }
    return m_actions->isLiked(*track);
}

void PlayerBarViewModel::toggleLike()
{
    const core::Track* track = shownTrack();
    if (track == nullptr) {
        return;
    }
    if (m_actions == nullptr) {
        m_liked = !m_liked;
        emit stateChanged();
        return;
    }
    // The heart moves with likedChanged; a refused like leaves it as it was.
    if (const std::optional<bool> liked = m_actions->toggleLike(*track); liked && *liked != m_liked) {
        m_liked = *liked;
        emit stateChanged();
    }
}

void PlayerBarViewModel::toggleMute()
{
    if (remote()) {
        // The protocol has no mute: this sends silence, or a middle level back.
        m_connect->remoteSetVolume(volume() > 0 ? 0 : 50);
        return;
    }
    m_player.setMuted(!m_player.muted());
}

void PlayerBarViewModel::share()
{
    if (const core::Track* track = shownTrack()) {
        emit shareRequested(*track);
    }
}

bool PlayerBarViewModel::prepareMenu()
{
    const core::Track* track = shownTrack();
    if (track == nullptr || m_trackMenu == nullptr) {
        return false;
    }
    core::Track song = *track;
    song.liked = m_liked;
    m_trackMenu->preparePlaying(song);
    return true;
}

void PlayerBarViewModel::seekToRatio(qreal ratio)
{
    const qreal total = totalSeconds();
    if (!std::isfinite(ratio) || total <= 0) {
        return;
    }
    seekTo(std::clamp<qreal>(ratio, 0, 1) * total);
}

void PlayerBarViewModel::skipBack()
{
    seekTo(elapsedSeconds() - BackSeconds);
}

void PlayerBarViewModel::skipAhead()
{
    seekTo(elapsedSeconds() + AheadSeconds);
}

void PlayerBarViewModel::seekTo(double asked)
{
    const qreal total = totalSeconds();
    const double seconds = std::max(0.0, total > 0 ? std::min(asked, total) : asked);
    if (remote()) {
        m_connect->remoteSeek(seconds);
        return;
    }
    m_player.seek(seconds);
}

void PlayerBarViewModel::setVolumeRatio(qreal ratio)
{
    if (!std::isfinite(ratio)) {
        return;
    }
    // The slider steps in whole percent, as the design's 0 to 100 range does.
    const int percent = qRound(std::clamp<qreal>(ratio, 0, 1) * 100);
    if (remote()) {
        m_connect->remoteSetVolume(percent);
        return;
    }
    m_player.setVolume(percent / 100.0);
}

QString PlayerBarViewModel::seekText() const
{
    const QString total = totalText();
    return total.isEmpty() ? elapsedText() : tr("%1 of %2").arg(elapsedText(), total);
}

QString PlayerBarViewModel::seekLabelAt(qreal ratio) const
{
    const qreal total = totalSeconds();
    if (!hasTrack() || total <= 0) {
        return {};
    }
    return core::clockText(std::clamp<qreal>(ratio, 0, 1) * total);
}

QString PlayerBarViewModel::volumeLabelAt(qreal ratio) const
{
    // The value a press there sets, rounded to the slider's step of 1.
    return QStringLiteral("%1%").arg(qRound(std::clamp<qreal>(ratio, 0, 1) * 100));
}

} // namespace lmp::ui
