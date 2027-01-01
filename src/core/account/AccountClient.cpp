#include "core/account/AccountClient.h"

#include "core/app/AppIdentity.h"

#include <QJsonDocument>
#include <QUrlQuery>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QFuture>

#include <algorithm>
#include <optional>

namespace lmp::core::account {

namespace {

template <typename T>
[[nodiscard]] QFuture<Result<T>> failedFuture(Failure failure)
{
    return QtFuture::makeReadyValueFuture(Result<T>(std::move(failure)));
}

// Header values must not carry line breaks or other control characters,
// which could end the header early.
[[nodiscard]] bool isSafeHeaderText(const QString& value)
{
    return std::none_of(value.cbegin(), value.cend(), [](QChar character) {
        const char16_t unit = character.unicode();
        return unit < 0x20 || unit == 0x7f;
    });
}

[[nodiscard]] std::optional<Failure> validateCall(const AccountCall& call, bool configured)
{
    // Details never quote the path or the session: both can carry secrets.
    if (!configured) {
        return Failure::of(FailureKind::NotAvailable, QStringLiteral("account service is not configured"));
    }
    if (!call.pathAndQuery.startsWith(QLatin1StringView("/v1/"))
        || call.pathAndQuery.startsWith(QLatin1StringView("//"))) {
        return Failure::of(FailureKind::Unknown, QStringLiteral("account path is invalid"));
    }
    if (!isSafeHeaderText(call.bearerSession)) {
        return Failure::of(FailureKind::Unknown, QStringLiteral("account session is not valid header text"));
    }
    return std::nullopt;
}

} // namespace

AccountClient::AccountClient(net::IHttpTransport& transport, const PrivateConfig& config, LoopbackHttp loopback)
    : m_transport(transport)
    , m_services(transport)
    , m_builtInOrigin(normalizeTrustedAccountOrigin(config.accountApiOrigin, loopback))
    , m_builtInFrontendOrigin(normalizeTrustedAccountOrigin(config.accountFrontendOrigin, loopback))
    , m_builtInMediaOrigin(config.withDefaults().accountMediaOrigin)
    , m_builtInLoopback(loopback)
    , m_baseOrigin(m_builtInOrigin)
    , m_frontendOrigin(m_builtInFrontendOrigin)
    , m_loopback(loopback)
{
}

void AccountClient::setServer(const std::optional<AccountServer>& server)
{
    m_server = server;
    if (!server) {
        m_baseOrigin = m_builtInOrigin;
        m_frontendOrigin = m_builtInFrontendOrigin;
        m_loopback = m_builtInLoopback;
        return;
    }
    // A server read back from settings or a description was checked under
    // this rule already; checking again keeps an invalid one from being used.
    m_baseOrigin = normalizeTrustedAccountOrigin(server->origin, AccountServerHttp);
    m_frontendOrigin.clear();
    m_loopback = AccountServerHttp;
}

AccountMediaTrust AccountClient::mediaTrust() const
{
    if (!m_server) {
        return {.origin = m_builtInMediaOrigin, .httpRule = m_loopback};
    }
    if (m_server->isService()) {
        return {.origin = {}, .httpRule = m_loopback, .directFiles = services::songFilesStart(*m_server)};
    }
    return {.origin = m_baseOrigin, .httpRule = m_loopback};
}

QFuture<Result<AccountServer>> AccountClient::describeServer(const AccountServerAddress& address)
{
    const QString trusted = normalizeTrustedAccountOrigin(address.origin, AccountServerHttp);
    if (trusted.isEmpty()) {
        return failedFuture<AccountServer>(Failure::of(FailureKind::NotAvailable, QStringLiteral("server address is not usable")));
    }
    if (address.kind != AccountServerKind::Compatible) {
        return m_services.describe({.origin = trusted, .path = address.path, .kind = address.kind});
    }
    net::HttpRequest request;
    request.method = net::HttpMethod::Get;
    request.url = QUrl(trusted + address.path + QStringLiteral("/v1/server"), QUrl::StrictMode);
    request.timeout = std::chrono::seconds(10);
    request.redirects = net::RedirectPolicy::Refuse;
    request.maxResponseBytes = 64 * 1024;
    request.headers.append({QByteArrayLiteral("X-Requested-With"), AppIdentity::accountRequestedWith().toUtf8()});
    request.headers.append({QByteArrayLiteral("Accept"), QByteArrayLiteral("application/json")});
    return m_transport.send(request).then([trusted](const Result<net::HttpResponse>& response) -> Result<AccountServer> {
        if (!response) {
            return response.failure();
        }
        std::optional<AccountServer> server = parseAccountServer(response.value().body, trusted);
        if (!server) {
            return Failure::of(FailureKind::InvalidResponse, QStringLiteral("answer is not a server description"));
        }
        return std::move(*server);
    });
}

QFuture<Result<QString>> AccountClient::signInWithPassword(const QString& name, const QString& password)
{
    if (!m_server || !m_server->passwordSignIn) {
        return failedFuture<QString>(Failure::of(FailureKind::NotAvailable, QStringLiteral("server has no password sign-in")));
    }
    const QJsonObject payload{
        {QStringLiteral("name"), name},
        {QStringLiteral("password"), password},
    };
    AccountCall call;
    call.method = net::HttpMethod::Post;
    call.pathAndQuery = QStringLiteral("/v1/auth/password");
    call.jsonBody = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    return send(call).then([](const Result<net::HttpResponse>& response) -> Result<QString> {
        if (!response) {
            return response.failure();
        }
        QString bearer = parseAccountBearerSession(response.value().body);
        if (bearer.isEmpty()) {
            return Failure::of(FailureKind::InvalidResponse, QStringLiteral("sign-in answer holds no valid session"));
        }
        return bearer;
    });
}

QUrl AccountClient::managementUrl() const
{
    if (m_frontendOrigin.isEmpty()) {
        return {};
    }
    return QUrl(m_frontendOrigin + QStringLiteral("/account"), QUrl::StrictMode);
}

QString AccountClient::authorizeUrl(const QString& redirectUri, const PkceTransaction& transaction) const
{
    if (!m_server || !m_server->oauth) {
        return buildAccountAuthorizeUrl(m_baseOrigin, redirectUri, transaction);
    }
    if (m_baseOrigin.isEmpty() || redirectUri.isEmpty() || transaction.state.isEmpty()
        || transaction.challenge.isEmpty()) {
        return {};
    }
    QUrlQuery query;
    const auto add = [&query](const QString& name, const QString& value) {
        query.addQueryItem(name, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    };
    add(QStringLiteral("client_id"), m_server->oauth->clientId);
    add(QStringLiteral("response_type"), QStringLiteral("code"));
    add(QStringLiteral("scope"), QStringLiteral("openid"));
    add(QStringLiteral("redirect_uri"), redirectUri);
    add(QStringLiteral("state"), transaction.state);
    add(QStringLiteral("code_challenge"), transaction.challenge);
    add(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    return m_baseOrigin + m_server->oauth->authorizePath + QLatin1Char('?') + query.toString(QUrl::FullyEncoded);
}

net::HttpRequest AccountClient::serverRequest(const QString& origin, const QString& path, QByteArray body,
                                              const QByteArray& contentType, const QString& bearer)
{
    net::HttpRequest request;
    request.method = net::HttpMethod::Post;
    request.url = QUrl(origin + path, QUrl::StrictMode);
    request.timeout = std::chrono::seconds(20);
    request.redirects = net::RedirectPolicy::Refuse;
    request.maxResponseBytes = 64 * 1024;
    request.headers.append({QByteArrayLiteral("X-Requested-With"), AppIdentity::accountRequestedWith().toUtf8()});
    request.headers.append({QByteArrayLiteral("Accept"), QByteArrayLiteral("application/json")});
    if (!bearer.isEmpty()) {
        request.headers.append({QByteArrayLiteral("Authorization"), "Bearer " + bearer.toUtf8()});
    }
    if (!contentType.isEmpty()) {
        request.headers.append({QByteArrayLiteral("Content-Type"), contentType});
    }
    request.body = std::move(body);
    return request;
}

QFuture<Result<QString>> AccountClient::exchangeOAuthCode(const QString& code, const QString& redirectUri,
                                                          const QString& verifier)
{
    const OAuthBrowserSignIn oauth = *m_server->oauth;
    const QString origin = m_baseOrigin;
    QUrlQuery form;
    const auto add = [&form](const QString& name, const QString& value) {
        form.addQueryItem(name, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    };
    add(QStringLiteral("grant_type"), QStringLiteral("authorization_code"));
    add(QStringLiteral("code"), code);
    add(QStringLiteral("redirect_uri"), redirectUri);
    add(QStringLiteral("client_id"), oauth.clientId);
    add(QStringLiteral("code_verifier"), verifier);
    net::IHttpTransport& transport = m_transport;
    // The transport outlives the client, and the continuations capture only
    // copies and it, so they need no context object.
    return transport
        .send(serverRequest(origin, oauth.tokenPath, form.toString(QUrl::FullyEncoded).toLatin1(),
                            QByteArrayLiteral("application/x-www-form-urlencoded"), QString()))
        .then([&transport, origin, oauth](const Result<net::HttpResponse>& response) -> QFuture<Result<QString>> {
            if (!response) {
                return failedFuture<QString>(response.failure());
            }
            const QString token = parseAccountBearerSession(response.value().body);
            if (token.isEmpty()) {
                return failedFuture<QString>(
                    Failure::of(FailureKind::InvalidResponse, QStringLiteral("token answer holds no valid session")));
            }
            if (oauth.sessionPath.isEmpty()) {
                return QtFuture::makeReadyValueFuture(Result<QString>(token));
            }
            return transport.send(serverRequest(origin, oauth.sessionPath, QByteArray(), QByteArray(), token))
                .then([](const Result<net::HttpResponse>& session) -> Result<QString> {
                    if (!session) {
                        return session.failure();
                    }
                    QString bearer = parseAccountBearerSession(session.value().body);
                    if (bearer.isEmpty()) {
                        return Failure::of(FailureKind::InvalidResponse,
                                           QStringLiteral("session answer holds no valid session"));
                    }
                    return bearer;
                });
        })
        .unwrap();
}

QFuture<Result<net::HttpResponse>> AccountClient::send(const AccountCall& call)
{
    if (std::optional<Failure> invalid = validateCall(call, isConfigured())) {
        return failedFuture<net::HttpResponse>(std::move(*invalid));
    }
    if (m_server && m_server->isService()) {
        return m_services.answer(*m_server, {.method = call.method,
                                             .pathAndQuery = call.pathAndQuery,
                                             .bearerSession = call.bearerSession,
                                             .jsonBody = call.jsonBody,
                                             .knownMark = call.knownMark});
    }

    net::HttpRequest request;
    request.method = call.method;
    request.url = QUrl(m_baseOrigin + call.pathAndQuery, QUrl::StrictMode);
    request.timeout = call.timeout;
    request.redirects = net::RedirectPolicy::Refuse;
    request.maxResponseBytes = call.maxResponseBytes;
    request.headersOnly = call.headersOnly;
    request.headers.append({QByteArrayLiteral("X-Requested-With"), AppIdentity::accountRequestedWith().toUtf8()});
    request.headers.append({QByteArrayLiteral("X-Music-Api"), AppIdentity::accountMusicApi()});
    request.headers.append({QByteArrayLiteral("Accept"), QByteArrayLiteral("application/json")});
    if (!call.bearerSession.isEmpty()) {
        request.headers.append({QByteArrayLiteral("Authorization"), "Bearer " + call.bearerSession.toUtf8()});
    }
    if (!call.jsonBody.isEmpty()) {
        request.headers.append({QByteArrayLiteral("Content-Type"), QByteArrayLiteral("application/json; charset=utf-8")});
        request.body = call.jsonBody;
    }
    return m_transport.send(request);
}

QFuture<Result<QString>> AccountClient::exchangeCode(const QString& code, const QString& redirectUri,
                                                     const QString& verifier)
{
    if (m_server && m_server->oauth) {
        if (m_baseOrigin.isEmpty()) {
            return failedFuture<QString>(Failure::of(FailureKind::NotAvailable, QStringLiteral("account service is not configured")));
        }
        return exchangeOAuthCode(code, redirectUri, verifier);
    }
    const QJsonObject payload{
        {QStringLiteral("grant_type"), QStringLiteral("authorization_code")},
        {QStringLiteral("client_id"), AppIdentity::accountClientId()},
        {QStringLiteral("redirect_uri"), redirectUri},
        {QStringLiteral("code"), code},
        {QStringLiteral("code_verifier"), verifier},
    };
    AccountCall call;
    call.method = net::HttpMethod::Post;
    call.pathAndQuery = QStringLiteral("/v1/sso/token");
    call.jsonBody = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    // A plain transform of the answer: it captures nothing that could be
    // gone when it runs, so it needs no context object.
    return send(call).then([](const Result<net::HttpResponse>& response) -> Result<QString> {
        if (!response) {
            return response.failure();
        }
        QString bearer = parseAccountBearerSession(response.value().body);
        if (bearer.isEmpty()) {
            return Failure::of(FailureKind::InvalidResponse, QStringLiteral("token answer holds no valid session"));
        }
        return bearer;
    });
}

QFuture<Result<AccountProfile>> AccountClient::fetchProfile(const QString& bearerSession)
{
    AccountCall call;
    call.method = net::HttpMethod::Get;
    call.pathAndQuery = QStringLiteral("/v1/auth/me");
    call.bearerSession = bearerSession;
    const LoopbackHttp loopback = m_loopback;
    // Empty for the built-in service, whose ids are used as they are.
    const QString scope = m_server ? m_baseOrigin + m_server->path : QString();
    return send(call).then([loopback, scope](const Result<net::HttpResponse>& response) -> Result<AccountProfile> {
        if (!response) {
            return response.failure();
        }
        AccountProfile profile = parseAccountProfile(response.value().body, loopback);
        if (!scope.isEmpty()) {
            profile.id = scopedOwnerId(scope, profile.id);
        }
        if (profile.id.isEmpty()) {
            return Failure::of(FailureKind::InvalidResponse, QStringLiteral("profile answer holds no valid owner"));
        }
        return profile;
    });
}

QFuture<Result<void>> AccountClient::logout(const QString& bearerSession)
{
    AccountCall call;
    call.method = net::HttpMethod::Post;
    call.pathAndQuery = QStringLiteral("/v1/auth/logout");
    call.bearerSession = bearerSession;
    call.jsonBody = QByteArrayLiteral("{}");
    return send(call).then([](const Result<net::HttpResponse>& response) -> Result<void> {
        if (!response) {
            return response.failure();
        }
        return Result<void>::success();
    });
}

} // namespace lmp::core::account
