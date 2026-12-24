#include "ui/settings/SourceModeViewModel.h"

#include <QFuture>
#include <QUrl>
#include <QVariantMap>

#include <optional>

#include "core/account/AccountClient.h"
#include "core/account/AccountServerChoice.h"
#include "core/account/AccountSessionService.h"
#include "core/account/AccountSessionState.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/async/Result.h"
#include "core/db/LibraryQueries.h"
#include "core/db/LibraryQueryTypes.h"
#include "core/mode/ModeService.h"
#include "core/mode/SourceMode.h"
#include "core/net/UserMessages.h"
#include "core/provider/ProviderClient.h"
#include "platform/IExternalLinks.h"

namespace lmp::ui {

namespace {

using core::account::AccountSessionState;
using core::mode::ApiKeyConnectOutcome;
using core::mode::ApiKeyDisconnectOutcome;
using core::mode::SourceMode;

// What the form says after a connect, in the current app's words where it
// had them.
QString connectStatusText(ApiKeyConnectOutcome outcome)
{
    switch (outcome) {
    case ApiKeyConnectOutcome::Connected:
        return SourceModeViewModel::tr("Configured");
    case ApiKeyConnectOutcome::MissingAddress:
        return SourceModeViewModel::tr("Missing provider URL");
    case ApiKeyConnectOutcome::InvalidAddress:
        return SourceModeViewModel::tr("Enter an http or https address");
    case ApiKeyConnectOutcome::MissingKey:
        return SourceModeViewModel::tr("Enter a new API key");
    case ApiKeyConnectOutcome::InvalidKey:
        return SourceModeViewModel::tr("This key has characters that cannot be sent");
    case ApiKeyConnectOutcome::Unauthorized:
        return SourceModeViewModel::tr("Unauthorized");
    case ApiKeyConnectOutcome::Unavailable:
        return SourceModeViewModel::tr("Provider unavailable");
    case ApiKeyConnectOutcome::Busy:
        return SourceModeViewModel::tr("Cleanup is in progress");
    case ApiKeyConnectOutcome::StorageFailed:
        return SourceModeViewModel::tr("Could not store API key");
    case ApiKeyConnectOutcome::Superseded:
        break;
    }
    return {};
}

QString disconnectStatusText(ApiKeyDisconnectOutcome outcome)
{
    switch (outcome) {
    case ApiKeyDisconnectOutcome::Disconnected:
        return SourceModeViewModel::tr("Not configured");
    case ApiKeyDisconnectOutcome::AddressCleanupFailed:
        return SourceModeViewModel::tr("API key removed; provider URL cleanup failed");
    case ApiKeyDisconnectOutcome::KeyRemovalFailed:
        return SourceModeViewModel::tr("Could not remove API key");
    case ApiKeyDisconnectOutcome::Busy:
        return SourceModeViewModel::tr("Cleanup is in progress");
    }
    return {};
}

std::optional<SourceMode> modeFromName(const QString& name)
{
    if (name == core::mode::LocalOnlyModeName) {
        return SourceMode::LocalOnly;
    }
    if (name == core::mode::ApiKeyModeName) {
        return SourceMode::ApiKey;
    }
    if (name == core::mode::AccountModeName) {
        return SourceMode::Account;
    }
    if (name == core::mode::MelometaModeName) {
        return SourceMode::Melometa;
    }
    return std::nullopt;
}

QVariantMap card(SourceMode mode, const QString& title, const QString& description, const QString& iconName)
{
    return {
        {QStringLiteral("mode"), QString(core::mode::sourceModeName(mode))},
        {QStringLiteral("title"), title},
        {QStringLiteral("description"), description},
        {QStringLiteral("iconName"), iconName},
    };
}

void setState(QVariantMap& card, bool selected, bool ready, bool enabled, const QString& status, bool statusReady)
{
    card.insert(QStringLiteral("selected"), selected);
    card.insert(QStringLiteral("enabled"), enabled);
    card.insert(QStringLiteral("badge"), selected ? SourceModeViewModel::tr("ACTIVE")
                                                  : (ready ? SourceModeViewModel::tr("READY")
                                                           : SourceModeViewModel::tr("SET UP")));
    card.insert(QStringLiteral("status"), status);
    card.insert(QStringLiteral("statusReady"), statusReady);
}

} // namespace

SourceModeViewModel::SourceModeViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_mode(parts.mode)
    , m_session(parts.session)
    , m_accountClient(parts.accountClient)
    , m_signOut(parts.signOut)
    , m_serverChoice(parts.serverChoice)
    , m_links(parts.links)
    , m_library(parts.library)
    , m_offersMelometa(parts.offersMelometa)
{
    connect(&m_mode, &core::mode::ModeService::changed, this, &SourceModeViewModel::changed);
    connect(&m_session, &core::account::AccountSessionService::stateChanged, this, &SourceModeViewModel::changed);
    connect(&m_serverChoice, &core::account::AccountServerChoice::changed, this, &SourceModeViewModel::changed);
}

QString SourceModeViewModel::mode() const
{
    return QString(core::mode::sourceModeName(m_mode.mode()));
}

QString SourceModeViewModel::localStatus() const
{
    if (m_library == nullptr) {
        return tr("Local library ready");
    }
    const core::db::LibraryStats stats = m_library->libraryStats();
    return tr("%1 tracks · %2 albums indexed").arg(stats.songCount).arg(stats.albumCount);
}

QVariantList SourceModeViewModel::cards() const
{
    const SourceMode current = m_mode.mode();
    const bool accountAvailable = m_session.isAvailable();
    const bool providerReady = m_mode.isAvailable(SourceMode::ApiKey);

    QVariantMap offline = card(SourceMode::LocalOnly, tr("Offline"),
                               tr("Everything plays from your music folder. Nothing leaves this PC."),
                               QStringLiteral("laptop"));
    setState(offline, current == SourceMode::LocalOnly, true, true, localStatus(), true);

    QVariantMap account = card(SourceMode::Account, tr("Account"),
                               tr("Sync your library and playlists across your devices."), QStringLiteral("person"));
    QString accountStatusLine;
    if (signedIn()) {
        const QString username = m_session.profile().username;
        if (const std::optional<core::account::AccountServer>& server = m_serverChoice.server()) {
            accountStatusLine = tr("Signed in · %1").arg(server->name);
        } else {
            accountStatusLine = username.isEmpty() ? tr("Signed in") : tr("Signed in as @%1").arg(username);
        }
    } else {
        accountStatusLine = accountAvailable ? tr("Not signed in") : tr("Unavailable in this build");
    }
    setState(account, current == SourceMode::Account, signedIn(), accountAvailable, accountStatusLine, signedIn());

    QVariantMap apiKey = card(SourceMode::ApiKey, tr("API key"), tr("Point the app at your own Music API provider."),
                              QStringLiteral("lock"));
    setState(apiKey, current == SourceMode::ApiKey, providerReady, true,
             providerReady ? tr("Provider configured") : tr("No provider configured"), providerReady);

    if (!melometaShown()) {
        return {offline, account, apiKey};
    }

    QVariantMap melometa = card(SourceMode::Melometa, tr("Melometa"),
                                tr("Search and browse music from around the world. No account needed."),
                                QStringLiteral("browse"));
    setState(melometa, current == SourceMode::Melometa, true, true, tr("Ready"), true);
    return {melometa, offline, account, apiKey};
}

bool SourceModeViewModel::libraryOnThisPc() const
{
    return core::mode::keepsLibraryOnThisPc(m_mode.mode());
}

bool SourceModeViewModel::melometaShown() const
{
    // Kept while it is in use, so its card is never missing then.
    return m_offersMelometa || m_mode.mode() == SourceMode::Melometa;
}

bool SourceModeViewModel::apiKeyShown() const
{
    return m_mode.apiKeySelected();
}

QString SourceModeViewModel::providerBaseUrl() const
{
    const QString saved = m_mode.providerBaseUrl();
    return saved.isEmpty() ? QString(core::provider::DefaultProviderBaseUrl) : saved;
}

bool SourceModeViewModel::providerConnected() const
{
    return m_mode.isAvailable(SourceMode::ApiKey);
}

bool SourceModeViewModel::accountShown() const
{
    return m_mode.accountSelected();
}

bool SourceModeViewModel::signedIn() const
{
    const AccountSessionState state = m_session.state();
    return state == AccountSessionState::Validated || state == AccountSessionState::Offline;
}

bool SourceModeViewModel::signingIn() const
{
    return m_session.state() == AccountSessionState::SigningIn;
}

bool SourceModeViewModel::accountOffline() const
{
    return m_session.state() == AccountSessionState::Offline;
}

QString SourceModeViewModel::accountName() const
{
    const core::account::AccountProfile& profile = m_session.profile();
    const QString name = profile.displayName.isEmpty() ? profile.username : profile.displayName;
    return name.isEmpty() ? tr("Account") : name;
}

QString SourceModeViewModel::accountUsername() const
{
    const QString username = m_session.profile().username;
    return username.isEmpty() ? QString() : QStringLiteral("@") + username;
}

QString SourceModeViewModel::accountPlan() const
{
    const QString plan = m_session.profile().planLabel;
    return plan.isEmpty() ? tr("Account library") : plan;
}

QString SourceModeViewModel::accountStatus() const
{
    if (!m_session.isAvailable()) {
        return tr("Account integration is unavailable in this build.");
    }
    switch (m_session.state()) {
    case AccountSessionState::SigningIn:
        return tr("Waiting for browser sign-in...");
    case AccountSessionState::Validated:
        return tr("Connected");
    case AccountSessionState::Offline:
        return tr("Offline. Showing the cached account library.");
    case AccountSessionState::SignedOut:
        break;
    }
    return failureText().value_or(tr("Not signed in"));
}

bool SourceModeViewModel::accountStatusError() const
{
    return m_session.isAvailable() && failureText().has_value();
}

std::optional<QString> SourceModeViewModel::failureText() const
{
    if (m_session.state() != AccountSessionState::SignedOut) {
        return std::nullopt;
    }
    const std::optional<core::Failure>& failure = m_session.lastFailure();
    if (!failure) {
        return std::nullopt;
    }
    const std::optional<core::net::UserMessage> message = core::net::userMessageForSignInFailure(*failure);
    if (!message) {
        return std::nullopt;
    }
    return core::net::userMessageText(*message);
}

bool SourceModeViewModel::canManageAccount() const
{
    return signedIn() && m_accountClient.managementUrl().isValid();
}

void SourceModeViewModel::choose(const QString& name)
{
    const std::optional<SourceMode> wanted = modeFromName(name);
    if (!wanted || *wanted == m_mode.mode()) {
        return;
    }
    // Its session comes from a browser round trip, so signing in comes
    // first and switches the mode itself.
    if (*wanted == SourceMode::Account && !m_mode.isAvailable(SourceMode::Account)) {
        if (m_session.isAvailable()) {
            emit signInRequested();
        }
        return;
    }
    if (!m_mode.setMode(*wanted)) {
        // Refused: the cards still show the mode the service kept.
        emit changed();
    }
}

void SourceModeViewModel::connectProvider(const QString& baseUrl, const QString& apiKey)
{
    const quint64 attempt = ++m_connectAttempt;
    m_connecting = true;
    setApiKeyStatus(tr("Connecting..."));
    m_mode.connectApiKey(baseUrl, apiKey).then(this, [this, attempt](ApiKeyConnectOutcome outcome) {
        // A newer connect or a disconnect has its own status.
        if (attempt != m_connectAttempt) {
            return;
        }
        m_connecting = false;
        setApiKeyStatus(connectStatusText(outcome));
        if (outcome == ApiKeyConnectOutcome::Connected) {
            emit connected();
        }
    });
}

void SourceModeViewModel::disconnectProvider()
{
    ++m_connectAttempt;
    m_connecting = false;
    setApiKeyStatus(disconnectStatusText(m_mode.disconnectApiKey()));
    emit changed();
}

void SourceModeViewModel::beginSignIn()
{
    const quint64 attempt = ++m_signInAttempt;
    setSignInError(QString());
    setCheckingServer(false);
    watchSignIn(attempt, m_session.beginSignIn(), ServerSignIn::Browser);
}

void SourceModeViewModel::watchSignIn(quint64 attempt, const QFuture<core::Result<void>>& outcome,
                                      ServerSignIn method)
{
    QFuture<core::Result<void>> future = outcome;
    future.then(this, [this, attempt, method](const core::Result<void>& result) {
        // A click while waiting starts a new sign-in; the one it replaced
        // finishes as cancelled and must not touch the dialog.
        if (attempt != m_signInAttempt) {
            return;
        }
        if (!result) {
            const core::Failure& failure = result.failure();
            if (method == ServerSignIn::Password && failure.httpStatus == 401) {
                setSignInError(tr("That name and password don't match."));
                return;
            }
            if (failure.kind == core::FailureKind::RateLimited || failure.httpStatus == 429) {
                setSignInError(tr("Too many tries. Wait a few minutes and try again."));
                return;
            }
            const std::optional<core::net::UserMessage> message = core::net::userMessageForSignInFailure(failure);
            setSignInError(message ? core::net::userMessageText(*message) : QString());
            return;
        }
        if (!m_mode.setMode(SourceMode::Account)) {
            setSignInError(tr("Could not activate the account library."));
            return;
        }
        emit signInFinished();
    });
}

bool SourceModeViewModel::customServer() const
{
    return m_serverChoice.server().has_value();
}

QString SourceModeViewModel::serverName() const
{
    const std::optional<core::account::AccountServer>& server = m_serverChoice.server();
    return server ? server->name : QString();
}

QString SourceModeViewModel::serverAddress() const
{
    const std::optional<core::account::AccountServer>& server = m_serverChoice.server();
    if (!server) {
        return {};
    }
    const QUrl origin(server->origin);
    return origin.port() > 0 ? origin.host() + QLatin1Char(':') + QString::number(origin.port()) : origin.host();
}

bool SourceModeViewModel::serverBrowserSignIn() const
{
    const std::optional<core::account::AccountServer>& server = m_serverChoice.server();
    return !server || server->browserSignIn;
}

bool SourceModeViewModel::serverPasswordSignIn() const
{
    const std::optional<core::account::AccountServer>& server = m_serverChoice.server();
    return server && server->passwordSignIn;
}

void SourceModeViewModel::setCheckingServer(bool checking)
{
    if (m_checkingServer == checking) {
        return;
    }
    m_checkingServer = checking;
    emit changed();
}

void SourceModeViewModel::signInToServer(const QString& address)
{
    startServerSignIn(address, ServerSignIn::Browser, QString(), QString());
}

void SourceModeViewModel::signInToServerWithPassword(const QString& address, const QString& name,
                                                     const QString& password)
{
    if (name.trimmed().isEmpty() || password.isEmpty()) {
        ++m_signInAttempt;
        setSignInError(tr("Enter your name and password."));
        return;
    }
    startServerSignIn(address, ServerSignIn::Password, name.trimmed(), password);
}

void SourceModeViewModel::startServerSignIn(const QString& address, ServerSignIn method, const QString& name,
                                            const QString& password)
{
    const quint64 attempt = ++m_signInAttempt;
    setSignInError(QString());
    if (address.trimmed().isEmpty()) {
        setSignInError(tr("Enter your server's address."));
        return;
    }
    setCheckingServer(true);
    m_serverChoice.describe(address).then(
        this, [this, attempt, method, name, password](const core::Result<core::account::AccountServer>& described) {
            if (attempt != m_signInAttempt) {
                return;
            }
            setCheckingServer(false);
            if (!described) {
                const core::Failure& failure = described.failure();
                if (failure.detail == QLatin1StringView("address")) {
                    setSignInError(tr("That address can't be used. Use https, or http on your home network."));
                } else if (failure.kind == core::FailureKind::Network || failure.kind == core::FailureKind::Timeout) {
                    setSignInError(tr("Could not reach that server. Check the address."));
                } else {
                    setSignInError(tr("That isn't a compatible music server."));
                }
                return;
            }
            const core::account::AccountServer& server = described.value();
            if (!m_serverChoice.choose(server)) {
                setSignInError(tr("Sign out before choosing another server."));
                return;
            }
            if (method == ServerSignIn::Browser && !server.browserSignIn) {
                setSignInError(tr("This server signs in with a password."));
                return;
            }
            if (method == ServerSignIn::Password && !server.passwordSignIn) {
                setSignInError(tr("This server signs in through the browser."));
                return;
            }
            watchSignIn(attempt,
                        method == ServerSignIn::Browser ? m_session.beginSignIn()
                                                        : m_session.beginPasswordSignIn(name, password),
                        method);
        });
}

void SourceModeViewModel::useBuiltInServer()
{
    ++m_signInAttempt;
    setCheckingServer(false);
    setSignInError(QString());
    if (!m_serverChoice.choose(std::nullopt)) {
        setSignInError(tr("Sign out before choosing another server."));
    }
}

void SourceModeViewModel::cancelSignIn()
{
    ++m_signInAttempt;
    m_session.cancelSignIn();
    setSignInError(QString());
}

void SourceModeViewModel::clearSignInError()
{
    setSignInError(QString());
}

void SourceModeViewModel::manageAccount()
{
    const QUrl url = m_accountClient.managementUrl();
    if (url.isValid()) {
        [[maybe_unused]] const bool opened = m_links.open(url);
    }
}

void SourceModeViewModel::signOut()
{
    if (m_signingOut) {
        return;
    }
    m_signingOut = true;
    m_signOutError.clear();
    emit changed();
    m_signOut.signOut().then(this, [this](const core::account::AccountLogoutResult& result) {
        m_signingOut = false;
        if (!result.signedOut) {
            // Nothing changed; the hero keeps showing the session and why.
            m_signOutError =
                result.safeError.isEmpty() ? tr("The action could not be completed.") : result.safeError;
        }
        emit changed();
    });
}

void SourceModeViewModel::setApiKeyStatus(const QString& status)
{
    m_apiKeyStatus = status;
    emit apiKeyStatusChanged();
}

void SourceModeViewModel::setSignInError(const QString& error)
{
    if (m_signInError == error) {
        return;
    }
    m_signInError = error;
    emit signInErrorChanged();
}

} // namespace lmp::ui
