#include "core/playback/PlaybackSourceRouter.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/mode/ModeService.h"
#include "core/net/RemoteUrlPolicy.h"
#include "core/radiometa/StationOwner.h"

#include <QFileInfo>
#include <QFuture>

namespace lmp::core {

namespace {

[[nodiscard]] QFuture<Result<TrackSource>> refused()
{
    return QtFuture::makeReadyValueFuture(Result<TrackSource>(
        Failure::of(FailureKind::NotAvailable, QStringLiteral("remote songs need a music source"))));
}

} // namespace

PlaybackSourceRouter::PlaybackSourceRouter(TrackSourceResolver& local, TrackSourceResolver& account,
                                           TrackSourceResolver& addons, TrackSourceResolver& radiometa,
                                           const mode::ModeService& mode)
    : m_local(local)
    , m_account(account)
    , m_addons(addons)
    , m_radiometa(radiometa)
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
    return !isRemote(track) || !localFile(track).isEmpty() || remoteResolver(track) != nullptr;
}

bool PlaybackSourceRouter::addonPlays(const Track& track) const
{
    const auto offers = [this](addon::AddonAbility ability) { return m_mode.playbackAddonOffers(ability); };
    return offers(addon::AddonAbility::Match) || (addon::isAddonSong(track) && offers(addon::AddonAbility::Stream));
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

TrackSourceResolver* PlaybackSourceRouter::remoteResolver(const Track& track) const
{
    if (radiometa::isForRadiometa(track, m_mode)) {
        return m_mode.radiometaInUse() ? &m_radiometa : nullptr;
    }
    if (m_mode.accountSelected()) {
        return &m_account;
    }
    return addonPlays(track) ? &m_addons : nullptr;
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
    TrackSourceResolver* resolver = remoteResolver(track);
    return resolver != nullptr ? resolver->resolve(track) : refused();
}

QFuture<Result<TrackSource>> PlaybackSourceRouter::refresh(const Track& track)
{
    if (!isRemote(track) || playsFromDisk(track)) {
        return m_local.refresh(track);
    }
    TrackSourceResolver* resolver = remoteResolver(track);
    return resolver != nullptr ? resolver->refresh(track) : refused();
}

} // namespace lmp::core
