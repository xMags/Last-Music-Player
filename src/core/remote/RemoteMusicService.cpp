#include "core/remote/RemoteMusicService.h"

#include "core/account/AccountClient.h"
#include "core/account/AccountSessionService.h"
#include "core/catalog/CatalogClient.h"
#include "core/mode/ModeService.h"

namespace lmp::core::remote {

namespace {

[[nodiscard]] QFuture<Result<QByteArray>> refused(FailureKind kind, const QString& detail)
{
    return QtFuture::makeReadyValueFuture(Result<QByteArray>(Failure::of(kind, detail)));
}

} // namespace

RemoteMusicService::RemoteMusicService(Deps deps)
    : m_deps(deps)
{
}

track_keys::DownloadScope RemoteMusicService::downloadScope() const
{
    return {.mode = m_deps.mode.mode(), .ownerId = m_deps.session.profile().id};
}

QString RemoteMusicService::scopeKey() const
{
    const mode::RemoteScope scope = m_deps.mode.captureScope();
    switch (scope.mode) {
    case mode::SourceMode::Account:
        return QStringLiteral("account:") + QString::number(scope.generation);
    case mode::SourceMode::Addons:
        return QStringLiteral("addons:") + QString::number(scope.generation);
    case mode::SourceMode::LocalOnly:
        break;
    }
    return {};
}

QFuture<Result<QByteArray>> RemoteMusicService::ask(bool allowed, const AccountCall& call)
{
    const mode::RemoteScope scope = m_deps.mode.captureScope();
    if (!allowed || scope.mode != mode::SourceMode::Account) {
        return refused(FailureKind::NotAvailable, QStringLiteral("Not available in this mode."));
    }
    const std::optional<account::AccountOperationContext> context = m_deps.session.captureOperation();
    if (!context) {
        return refused(FailureKind::NotAvailable, QStringLiteral("Not signed in."));
    }
    mode::ModeService* modes = &m_deps.mode;
    account::AccountSessionService* session = &m_deps.session;
    return call(context->bearerSession)
        .then(modes, [modes, session, scope, context = *context](const Result<QByteArray>& answer) -> Result<QByteArray> {
            if (!modes->isCurrent(scope) || !session->isCurrent(context)) {
                return Failure::of(FailureKind::Cancelled, QStringLiteral("The music source changed."));
            }
            if (!answer && answer.failure().kind == FailureKind::Unauthorized) {
                session->handleUnauthorized(context);
            }
            return answer;
        });
}

QFuture<Result<QByteArray>> RemoteMusicService::search(const QString& query)
{
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        return refused(FailureKind::Unknown, QStringLiteral("Empty search."));
    }
    return ask(
        m_deps.mode.capabilities().searchOnline,
        [this, trimmed](const QString& bearer) { return m_deps.catalog.search(bearer, trimmed); });
}

QFuture<Result<QByteArray>> RemoteMusicService::related(const Track& seed)
{
    const QString link = seed.sourceUrl.trimmed();
    const QString reference = seed.sourceReference.trimmed();
    if (link.isEmpty()) {
        return refused(FailureKind::NotFound, QStringLiteral("This song has no link."));
    }
    return ask(
        m_deps.mode.capabilities().playRadio,
        [this, link, reference](const QString& bearer) { return m_deps.catalog.related(bearer, link, reference); });
}

QFuture<Result<QByteArray>> RemoteMusicService::resolve(const QString& sourceUrl, bool lowQuality)
{
    const QString link = sourceUrl.trimmed();
    // Every account plays its own songs, also one without a search.
    return ask(
        m_deps.mode.accountSelected(),
        [this, link, lowQuality](const QString& bearer) { return m_deps.account.resolve(bearer, link, lowQuality); });
}

void RemoteMusicService::prepare(const QString& sourceUrl, bool lowQuality)
{
    const bool allowed = m_deps.mode.builtInServiceSelected() && m_deps.mode.capabilities().searchOnline;
    const QString link = sourceUrl.trimmed();
    [[maybe_unused]] const QFuture<Result<QByteArray>> answer =
        ask(allowed, [this, link, lowQuality](const QString& bearer) {
            return m_deps.account.prepareSong(bearer, link, lowQuality)
                .then([](const Result<void>& told) -> Result<QByteArray> {
                    return told ? Result<QByteArray>(QByteArray()) : Result<QByteArray>(told.failure());
                });
        });
}

std::optional<catalog::ServiceBroadcast> RemoteMusicService::broadcastOf(const Track& track) const
{
    return m_deps.mode.builtInServiceSelected() ? catalog::serviceBroadcastOf(track) : std::nullopt;
}

QFuture<Result<QByteArray>> RemoteMusicService::broadcastAddress(const catalog::ServiceBroadcast& broadcast)
{
    const mode::Capabilities can = m_deps.mode.capabilities();
    const bool isStation = broadcast.kind == catalog::ServiceBroadcast::Kind::Station;
    return ask(isStation ? can.playStations : can.playPodcasts, [this, broadcast](const QString& bearer) {
        return m_deps.catalog.broadcastAddress(bearer, broadcast);
    });
}

QFuture<Result<QByteArray>> RemoteMusicService::lyrics(const lyrics::LyricsQuery& query)
{
    return ask(
        m_deps.mode.capabilities().showLyrics,
        [this, query](const QString& bearer) {
            account::AccountCall call;
            call.method = net::HttpMethod::Get;
            call.pathAndQuery = lyrics::lyricsPathAndQuery(query);
            call.bearerSession = bearer;
            return m_deps.account.send(call).then([](const Result<net::HttpResponse>& response) -> Result<QByteArray> {
                if (!response) {
                    return response.failure();
                }
                return response.value().body;
            });
        });
}

QFuture<Result<QByteArray>> RemoteMusicService::albumDetail(const account::LibraryArtistIdentity& identity,
                                                            const QString& artist)
{
    return ask(
        m_deps.mode.capabilities().openOnlineAlbumPages,
        [this, identity, artist](const QString& bearer) { return m_deps.catalog.providerAlbum(bearer, identity, artist); });
}

QFuture<Result<QByteArray>> RemoteMusicService::importCollection(const QString& url)
{
    const QString link = url.trimmed();
    return ask(
        m_deps.mode.capabilities().importFromLink,
        [this, link](const QString& bearer) { return m_deps.account.importCollection(bearer, link); });
}

} // namespace lmp::core::remote
