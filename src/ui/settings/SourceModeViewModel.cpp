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
#include "platform/IExternalLinks.h"

namespace lmp::ui {

namespace {

using core::account::AccountSessionState;
using core::mode::SourceMode;

std::optional<SourceMode> modeFromName(const QString& name)
{
    if (name == core::mode::LocalOnlyModeName) {
        return SourceMode::LocalOnly;
    }
    if (name == core::mode::AccountModeName) {
        return SourceMode::Account;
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

    // An account ends where it is managed.
    offline.insert(QStringLiteral("canTurnOff"), addonsOffered() && current == SourceMode::LocalOnly);
    account.insert(QStringLiteral("canTurnOff"), false);
    return {offline, account};
}

bool SourceModeViewModel::libraryOnThisPc() const
{
    return core::mode::keepsLibraryOnThisPc(m_mode.mode());
}

bool SourceModeViewModel::addonsOffered() const
{
    return m_mode.addonsOffered();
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
    if (!wanted) {
        return;
    }
    if (*wanted == m_mode.mode()) {
        const bool connected = *wanted != SourceMode::LocalOnly && m_mode.isAvailable(*wanted);
        if (addonsOffered() && !connected) {
            m_mode.turnOffSource();
        }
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

void SourceModeViewModel::setSignInError(const QString& error)
{
    if (m_signInError == error) {
        return;
    }
    m_signInError = error;
    emit signInErrorChanged();
}

} // namespace lmp::ui
