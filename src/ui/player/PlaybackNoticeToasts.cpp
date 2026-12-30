#include "ui/player/PlaybackNoticeToasts.h"

#include "core/mode/ModeService.h"
#include "core/model/DisplayTitle.h"
#include "core/radiometa/StationOwner.h"
#include "ui/toasts/ToastQueue.h"

namespace lmp::ui {

PlaybackNoticeToasts::PlaybackNoticeToasts(core::PlayerController& player, const core::mode::ModeService& mode,
                                           ToastQueue& toasts, QObject* parent)
    : QObject(parent)
    , m_mode(mode)
    , m_toasts(toasts)
{
    connect(&player, &core::PlayerController::playbackNotice, this,
            [this](core::PlayerController::PlaybackNotice notice, const core::Track& track, core::FailureKind reason) {
                show(notice, track, reason);
            });
}

void PlaybackNoticeToasts::showFileMissing(const core::Track& track)
{
    show(core::PlayerController::PlaybackNotice::FileMissing, track, core::FailureKind::NotFound);
}

void PlaybackNoticeToasts::show(core::PlayerController::PlaybackNotice notice, const core::Track& track,
                                core::FailureKind reason)
{
    using Notice = core::PlayerController::PlaybackNotice;
    if (notice == Notice::NeedsMusicSource && core::radiometa::isForRadiometa(track, m_mode)) {
        m_toasts.show(tr("Switch on Radiometa under Addons to play this station."), true);
        return;
    }
    if (notice == Notice::NeedsMusicSource && m_mode.capabilities().offerPlaybackSource) {
        emit playbackSourceNeeded();
        return;
    }
    const bool isAboutAddon = notice != Notice::RemoteFailuresStopped && notice != Notice::StationStopped
        && notice != Notice::FileMissing;
    const bool fromAddon = m_mode.mode() == core::mode::SourceMode::Addons && isAboutAddon;
    const QString title = core::displayTitle(track.title);
    m_toasts.show(fromAddon ? addonText(reason, title) : text(notice, title), true);
}

QString PlaybackNoticeToasts::addonText(core::FailureKind reason, const QString& title)
{
    switch (reason) {
    case core::FailureKind::NotAvailable:
        return tr("The key of your playback addon is missing. Add the addon again.");
    case core::FailureKind::Unauthorized:
    case core::FailureKind::Forbidden:
        return tr("Your playback addon doesn't accept its key any more. Add the addon again with a new key.");
    case core::FailureKind::Network:
    case core::FailureKind::Timeout:
    case core::FailureKind::Server:
        return tr("Your playback addon didn't answer. Check that it is running.");
    default:
        return text(core::PlayerController::PlaybackNotice::NoPlayableSource, title);
    }
}

QString PlaybackNoticeToasts::text(core::PlayerController::PlaybackNotice notice, const QString& title)
{
    using Notice = core::PlayerController::PlaybackNotice;
    switch (notice) {
    case Notice::NeedsMusicSource:
        return tr("Select a remote integration to play this track.");
    case Notice::NoPlayableSource:
        return title.isEmpty() ? tr("No playable source for this track.")
                               : tr("No playable source for \"%1\".").arg(title);
    case Notice::RemoteFailuresStopped:
        return tr("Could not play the next few tracks. Playback stopped.");
    case Notice::StationStopped:
        return tr("%1 stopped sending. Press Play to try again.").arg(title);
    case Notice::FileMissing:
        return title.isEmpty() ? tr("This song isn't on this PC any more.")
                               : tr("\"%1\" isn't on this PC any more.").arg(title);
    }
    return {};
}

} // namespace lmp::ui
