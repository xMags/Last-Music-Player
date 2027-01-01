#include "core/playback/AccountTrackSourceResolver.h"

#include "core/account/AccountUrlPolicy.h"
#include "core/net/RemoteUrlPolicy.h"
#include "core/remote/MediaAddresses.h"
#include "core/remote/RemoteMusicService.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "platform/INetworkStatus.h"

#include <QDateTime>
#include <QFuture>
#include <QUrl>

#include <optional>
#include <utility>

namespace lmp::core {

namespace {

[[nodiscard]] QFuture<Result<TrackSource>> ready(Result<TrackSource> result)
{
    return QtFuture::makeReadyValueFuture(std::move(result));
}

[[nodiscard]] TrackSource ownSource(const QUrl& address)
{
    TrackSource source(address);
    // Somebody else entered it: it must not lead into the listener's network.
    source.reach = platform::BroadcastReach::InternetOnly;
    return source;
}

[[nodiscard]] bool isPlayable(const QString& stream, const account::AccountMediaTrust& media, qint64 now)
{
    if (!media.directFiles.isEmpty()) {
        return account::isDirectFileUrl(stream, media.directFiles, media.httpRule);
    }
    return account::isTrustedAccountMediaUrl(stream, media.origin, account::AccountMediaScope::Stream, now,
                                             media.httpRule);
}

} // namespace

AccountTrackSourceResolver::AccountTrackSourceResolver(Dependencies dependencies)
    : m_deps(std::move(dependencies))
{
    if (!m_deps.now) {
        m_deps.now = [] { return QDateTime::currentMSecsSinceEpoch(); };
    }
}

QFuture<Result<TrackSource>> AccountTrackSourceResolver::resolve(const Track& track)
{
    if (const std::optional<catalog::ServiceBroadcast> broadcast = m_deps.remote.broadcastOf(track)) {
        return resolveBroadcast(*broadcast, Way::Own);
    }
    const account::AccountMediaTrust media = m_deps.mediaTrust();
    const QString trusted = remote::trustedAccountStreamUrl(track.filePath, media.origin, m_deps.now(), media.httpRule);
    if (!trusted.isEmpty()) {
        return ready(TrackSource(QUrl(trusted, QUrl::StrictMode)));
    }
    return resolveRemotely(track);
}

QFuture<Result<TrackSource>> AccountTrackSourceResolver::refresh(const Track& track)
{
    if (const std::optional<catalog::ServiceBroadcast> broadcast = m_deps.remote.broadcastOf(track)) {
        return resolveBroadcast(*broadcast, Way::Relay);
    }
    return resolveRemotely(track);
}

void AccountTrackSourceResolver::prepare(const Track& track)
{
    if (net::isHttpUrl(track.sourceUrl) && !m_deps.remote.broadcastOf(track)) {
        m_deps.remote.prepare(track.sourceUrl, wantsLowQuality());
    }
}

bool AccountTrackSourceResolver::wantsLowQuality() const
{
    return m_deps.settings.boolean(settings::keys::DataSaver, false) && m_deps.network.metered();
}

QFuture<Result<TrackSource>> AccountTrackSourceResolver::resolveRemotely(const Track& track)
{
    if (!net::isHttpUrl(track.sourceUrl)) {
        return ready(Failure::of(FailureKind::NotFound, QStringLiteral("song has no source address")));
    }
    const account::AccountMediaTrust media = m_deps.mediaTrust();
    const std::function<qint64()> now = m_deps.now;
    return m_deps.remote.resolve(track.sourceUrl, wantsLowQuality())
        .then([media, now](const Result<QByteArray>& answer) -> Result<TrackSource> {
            if (!answer) {
                return answer.failure();
            }
            const remote::ResolvedStream resolved = remote::parseResolvedStream(answer.value());
            const QString& stream = resolved.streamUrl;
            if (!isPlayable(stream, media, now())) {
                return Failure::of(FailureKind::NotFound, QStringLiteral("no playable stream in the answer"));
            }
            return TrackSource(QUrl(stream, QUrl::StrictMode), resolved.format);
        });
}

QFuture<Result<TrackSource>> AccountTrackSourceResolver::resolveBroadcast(const catalog::ServiceBroadcast& broadcast,
                                                                          Way way)
{
    const account::AccountMediaTrust media = m_deps.mediaTrust();
    const std::function<qint64()> now = m_deps.now;
    return m_deps.remote.broadcastAddress(broadcast).then(
        [media, now, way](const Result<QByteArray>& answer) -> Result<TrackSource> {
            if (!answer) {
                return answer.failure();
            }
            const Result<catalog::BroadcastAddress> address = catalog::parseBroadcastAddress(answer.value());
            if (!address) {
                return address.failure();
            }
            if (way == Way::Own) {
                return ownSource(address.value().own);
            }
            // Nothing would come through the service either; asked again, it may.
            if (address.value().isQuiet) {
                return Failure::of(FailureKind::NotFound, QStringLiteral("the station sends nothing at the moment"));
            }
            const QString& relay = address.value().relay;
            if (!account::isTrustedAccountMediaUrl(relay, media.origin, account::AccountMediaScope::Stream, now(),
                                                   media.httpRule)) {
                return Failure::of(FailureKind::NotFound, QStringLiteral("no playable stream in the answer"));
            }
            return TrackSource(QUrl(relay, QUrl::StrictMode));
        });
}

} // namespace lmp::core
