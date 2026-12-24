#include "core/playback/PlaybackSourceRouter.h"

#include "core/mode/ModeService.h"
#include "core/net/RemoteUrlPolicy.h"

#include <QFileInfo>
#include <QFuture>

namespace lmp::core {

PlaybackSourceRouter::PlaybackSourceRouter(TrackSourceResolver& local, TrackSourceResolver& account,
                                           TrackSourceResolver& provider, TrackSourceResolver& addons,
                                           const mode::ModeService& mode)
    : m_local(local)
    , m_account(account)
    , m_provider(provider)
    , m_addons(addons)
    , m_mode(mode)
{
}

bool PlaybackSourceRouter::isRemote(const Track& track)
{
    return track.isRemote() || net::isHttpUrl(track.filePath) || net::isHttpUrl(track.sourceUrl);
}

bool PlaybackSourceRouter::playsFromDisk(const Track& track)
{
    // A song with its own file here: a file of this PC, or a downloaded
    // song (which keeps its address, and stays an account song when it came
    // from the account). The file wins while it is there.
    return !track.filePath.isEmpty() && !net::isHttpUrl(track.filePath) && QFileInfo(track.filePath).isFile();
}

bool PlaybackSourceRouter::canPlay(const Track& track) const
{
    if (!isRemote(track) || !localFile(track).isEmpty()) {
        return true;
    }
    return m_mode.accountSelected() || m_mode.apiKeySelected() || addonPlays();
}

bool PlaybackSourceRouter::addonPlays() const
{
    return m_mode.mode() == mode::SourceMode::Addons && m_mode.playbackAddonReady();
}

QString PlaybackSourceRouter::localFile(const Track& track) const
{
    if (playsFromDisk(track)) {
        return track.filePath;
    }
    if (!isRemote(track)) {
        return {};
    }
    return m_downloaded ? m_downloaded(track) : QString();
}

TrackSourceResolver* PlaybackSourceRouter::remoteResolver(Result<TrackSource>& refusal) const
{
    if (m_mode.accountSelected()) {
        return &m_account;
    }
    if (m_mode.apiKeySelected()) {
        return &m_provider;
    }
    if (addonPlays()) {
        return &m_addons;
    }
    refusal = Failure::of(FailureKind::NotAvailable, QStringLiteral("remote songs need a music source"));
    return nullptr;
}

QFuture<Result<TrackSource>> PlaybackSourceRouter::resolve(const Track& track)
{
    if (!isRemote(track) || playsFromDisk(track)) {
        return m_local.resolve(track);
    }
    if (m_downloaded) {
        if (const QString file = m_downloaded(track); !file.isEmpty()) {
            return QtFuture::makeReadyValueFuture(Result<TrackSource>(QUrl::fromLocalFile(file)));
        }
    }
    Result<TrackSource> refusal = Failure::of(FailureKind::Unknown);
    if (TrackSourceResolver* resolver = remoteResolver(refusal)) {
        return resolver->resolve(track);
    }
    return QtFuture::makeReadyValueFuture(refusal);
}

QFuture<Result<TrackSource>> PlaybackSourceRouter::refresh(const Track& track)
{
    if (!isRemote(track) || playsFromDisk(track)) {
        return m_local.refresh(track);
    }
    Result<TrackSource> refusal = Failure::of(FailureKind::Unknown);
    if (TrackSourceResolver* resolver = remoteResolver(refusal)) {
        return resolver->refresh(track);
    }
    return QtFuture::makeReadyValueFuture(refusal);
}

} // namespace lmp::core
