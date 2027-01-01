#include "ui/settings/SourceModeViewModel.h"

#include <QFuture>
#include <QUrl>

#include <optional>

#include "core/account/AccountClient.h"
#include "core/account/AccountServerChoice.h"
#include "core/account/AccountSessionService.h"
#include "core/account/AccountSessionState.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/account/services/MusicService.h"
#include "core/async/Result.h"
#include "core/mode/ModeService.h"
#include "core/mode/SourceMode.h"
#include "core/net/UserMessages.h"
#include "platform/IExternalLinks.h"

namespace lmp::ui {

using core::account::AccountServer;
using core::account::AccountServerKind;
using core::account::AccountSessionState;

namespace {

[[nodiscard]] AccountServerKind kindOf(SourceModeViewModel::Service service)
{
    switch (service) {
    case SourceModeViewModel::Service::Jellyfin:
        return AccountServerKind::Jellyfin;
    case SourceModeViewModel::Service::Subsonic:
        return AccountServerKind::Subsonic;
    case SourceModeViewModel::Service::Emby:
        return AccountServerKind::Emby;
    case SourceModeViewModel::Service::BuiltIn:
    case SourceModeViewModel::Service::CompatibleServer:
        break;
    }
    return AccountServerKind::Compatible;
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
{
    connect(&m_mode, &core::mode::ModeService::changed, this, &SourceModeViewModel::changed);
    connect(&m_session, &core::account::AccountSessionService::stateChanged, this, &SourceModeViewModel::changed);
    connect(&m_serverChoice, &core::account::AccountServerChoice::changed, this, &SourceModeViewModel::changed);
}

bool SourceModeViewModel::onlyThisPc() const
{
    return m_mode.onlyThisPc();
}

void SourceModeViewModel::setOnlyThisPc(bool only)
{
    m_mode.setOnlyThisPc(only);
}

bool SourceModeViewModel::signInOffered() const
{
    return m_accountClient.hasBuiltInService();
}

void SourceModeViewModel::requestSignIn()
{
    if (signInOffered()) {
        emit signInRequested();
    }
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

QString SourceModeViewModel::accountPlan() const
{
    const QString plan = m_session.profile().planLabel;
    return plan.isEmpty() ? tr("Account library") : plan;
}

QString SourceModeViewModel::accountStatus() const
{
    if (signOutFailed()) {
        return m_signOutError;
    }
    if (signingIn()) {
        return tr("Waiting for browser sign-in...");
    }
    if (!signedIn()) {
        return failureText().value_or(tr("Not signed in"));
    }
    return onlyThisPc() ? tr("Paused") : signedInText();
}

QString SourceModeViewModel::signedInText() const
{
    if (const std::optional<core::account::AccountServer>& server = m_serverChoice.server()) {
        return tr("Signed in · %1").arg(server->name);
    }
    const QString username = m_session.profile().username;
    return username.isEmpty() ? tr("Signed in") : tr("Signed in as %1").arg(username);
}

bool SourceModeViewModel::accountStatusError() const
{
    return signOutFailed() || failureText().has_value();
}

bool SourceModeViewModel::signOutFailed() const
{
    return signedIn() && !m_signOutError.isEmpty();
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

void SourceModeViewModel::beginSignIn()
{
    const quint64 attempt = ++m_signInAttempt;
    setSignInError(QString());
    setCheckingServer(false);
    watchSignIn(attempt, m_session.beginSignIn(), SignInMethod::Browser);
}

void SourceModeViewModel::watchSignIn(quint64 attempt, const QFuture<core::Result<void>>& outcome,
                                      SignInMethod method)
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
            if (method == SignInMethod::Password && failure.detail == core::account::services::KeyOffered) {
                setSignInError(tr("That didn't work. This server may need an API key instead."));
                return;
            }
            if (method != SignInMethod::Browser && failure.httpStatus == 401) {
                setSignInError(method == SignInMethod::Key ? tr("That key didn't work.")
                                                           : tr("The name or password is wrong."));
                return;
            }
            if (failure.detail == core::account::services::TrialEnded) {
                setSignInError(tr("This server's Subsonic trial has ended."));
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
        // The session taking over from the addons may have switched already.
        if (!m_mode.accountSelected() && !m_mode.setMode(core::mode::SourceMode::Account)) {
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

SourceModeViewModel::Service SourceModeViewModel::service() const
{
    const std::optional<AccountServer>& server = m_serverChoice.server();
    if (!server) {
        return Service::BuiltIn;
    }
    switch (server->kind) {
    case AccountServerKind::Jellyfin:
        return Service::Jellyfin;
    case AccountServerKind::Subsonic:
        return Service::Subsonic;
    case AccountServerKind::Emby:
        return Service::Emby;
    case AccountServerKind::Compatible:
        break;
    }
    return Service::CompatibleServer;
}

QString SourceModeViewModel::serviceName() const
{
    switch (service()) {
    case Service::BuiltIn:
        return QStringLiteral("Last Music");
    case Service::Jellyfin:
        return QStringLiteral("Jellyfin");
    case Service::Subsonic:
        return QStringLiteral("Subsonic");
    case Service::Emby:
        return QStringLiteral("Emby");
    case Service::CompatibleServer:
        break;
    }
    return serverName();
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

void SourceModeViewModel::setCheckingServer(bool checking)
{
    if (m_checkingServer == checking) {
        return;
    }
    m_checkingServer = checking;
    emit changed();
}

void SourceModeViewModel::connectWithPassword(Service service, const QString& address, const QString& name,
                                              const QString& password)
{
    if (name.trimmed().isEmpty() || password.isEmpty()) {
        refuseSignIn(tr("Enter your name and password."));
        return;
    }
    startServerSignIn(address, {.service = service,
                                .method = SignInMethod::Password,
                                .name = name.trimmed(),
                                .password = password});
}

void SourceModeViewModel::connectWithKey(Service service, const QString& address, const QString& key)
{
    if (key.trimmed().isEmpty()) {
        refuseSignIn(tr("Enter your key."));
        return;
    }
    startServerSignIn(address,
                      {.service = service, .method = SignInMethod::Key, .name = {}, .password = key.trimmed()});
}

void SourceModeViewModel::connectInBrowser(const QString& address)
{
    startServerSignIn(address, {});
}

void SourceModeViewModel::refuseSignIn(const QString& error)
{
    ++m_signInAttempt;
    setCheckingServer(false);
    setSignInError(error);
}

void SourceModeViewModel::startServerSignIn(const QString& address, const ServerSignIn& signIn)
{
    if (address.trimmed().isEmpty()) {
        refuseSignIn(tr("Enter your server's address."));
        return;
    }
    const quint64 attempt = ++m_signInAttempt;
    setSignInError(QString());
    setCheckingServer(true);
    m_serverChoice.describe(address, kindOf(signIn.service))
        .then(this, [this, attempt, signIn](const core::Result<AccountServer>& described) {
            if (attempt != m_signInAttempt) {
                return;
            }
            setCheckingServer(false);
            if (!described) {
                setSignInError(describeFailureText(described.failure(), signIn.service));
                return;
            }
            continueAtServer(attempt, described.value(), signIn);
        });
}

QString SourceModeViewModel::describeFailureText(const core::Failure& failure, Service service)
{
    if (failure.detail == QLatin1StringView("address")) {
        return tr("That address can't be used. Use https, or http on your home network.");
    }
    if (failure.kind == core::FailureKind::Network || failure.kind == core::FailureKind::Timeout) {
        return tr("Could not reach that server. Check the address.");
    }
    switch (service) {
    case Service::Jellyfin:
        return tr("That isn't a %1 server.").arg(QStringLiteral("Jellyfin"));
    case Service::Subsonic:
        return tr("That isn't a %1 server.").arg(QStringLiteral("Subsonic"));
    case Service::Emby:
        return tr("That isn't a %1 server.").arg(QStringLiteral("Emby"));
    case Service::BuiltIn:
    case Service::CompatibleServer:
        break;
    }
    return tr("That isn't a compatible music server.");
}

void SourceModeViewModel::continueAtServer(quint64 attempt, const AccountServer& server, const ServerSignIn& signIn)
{
    if (!m_serverChoice.choose(server)) {
        setSignInError(tr("Sign out before choosing another server."));
        return;
    }
    if (signIn.method == SignInMethod::Browser) {
        if (!server.browserSignIn) {
            setSignInError(tr("This server signs in with a password."));
            return;
        }
        watchSignIn(attempt, m_session.beginSignIn(), signIn.method);
        return;
    }
    if (!server.passwordSignIn) {
        setSignInError(tr("This server signs in through the browser."));
        return;
    }
    watchSignIn(attempt, m_session.beginPasswordSignIn(signIn.name, signIn.password), signIn.method);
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
    setCheckingServer(false);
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
            // Nothing changed; the account keeps showing the session and why.
            m_signOutError =
                result.safeError.isEmpty() ? tr("The action could not be completed.") : result.safeError;
        }
        emit changed();
    });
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
