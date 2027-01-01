#pragma once

#include "core/account/AccountServer.h"
#include "core/async/Result.h"

#include <QFuture>
#include <QObject>
#include <QString>
#include <optional>
#include <QtQml/qqmlregistration.h>

namespace lmp::core::account {
class AccountSessionService;
class AccountSignOutCoordinator;
class AccountClient;
class AccountServerChoice;
} // namespace lmp::core::account

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::platform {
class IExternalLinks;
}

namespace lmp::ui {

// Where the music comes from (`App.source`): the account with its sign-in, the
// files on this PC, and the switch that leaves only those. A sign-in that
// succeeds takes over from the addons and turns that switch off.
//
// GUI thread only.
class SourceModeViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.source")

    // Only the music on this PC plays; the addons and the account pause.
    Q_PROPERTY(bool onlyThisPc READ onlyThisPc NOTIFY changed FINAL)

    // This build has an account service of its own to sign in to.
    Q_PROPERTY(bool signInOffered READ signInOffered NOTIFY changed FINAL)
    // The account is what the music comes from now.
    Q_PROPERTY(bool accountShown READ accountShown NOTIFY changed FINAL)
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY changed FINAL)
    Q_PROPERTY(bool signingIn READ signingIn NOTIFY changed FINAL)
    Q_PROPERTY(bool accountOffline READ accountOffline NOTIFY changed FINAL)
    Q_PROPERTY(QString accountName READ accountName NOTIFY changed FINAL)
    Q_PROPERTY(QString accountPlan READ accountPlan NOTIFY changed FINAL)
    // Who is signed in, or why nobody is.
    Q_PROPERTY(QString accountStatus READ accountStatus NOTIFY changed FINAL)
    // accountStatus is why the last sign-in, restore or sign-out failed.
    Q_PROPERTY(bool accountStatusError READ accountStatusError NOTIFY changed FINAL)
    // The build names an account page to send the user to.
    Q_PROPERTY(bool canManageAccount READ canManageAccount NOTIFY changed FINAL)

    // The sign-in dialog's error line; empty when there is none.
    Q_PROPERTY(QString signInError READ signInError NOTIFY signInErrorChanged FINAL)
    Q_PROPERTY(bool signingOut READ signingOut NOTIFY changed FINAL)
    // Where the account is: the built-in service, or a server or music
    // service the user chose by address ("customServer"), with the name of its
    // kind, its own name and its address (host and port).
    Q_PROPERTY(bool customServer READ customServer NOTIFY changed FINAL)
    Q_PROPERTY(Service service READ service NOTIFY changed FINAL)
    Q_PROPERTY(QString serviceName READ serviceName NOTIFY changed FINAL)
    Q_PROPERTY(QString serverName READ serverName NOTIFY changed FINAL)
    Q_PROPERTY(QString serverAddress READ serverAddress NOTIFY changed FINAL)
    // A typed address is being checked.
    Q_PROPERTY(bool checkingServer READ checkingServer NOTIFY changed FINAL)

public:
    // What an account can be with. CompatibleServer speaks this app's own
    // account API.
    enum class Service { BuiltIn, CompatibleServer, Jellyfin, Subsonic, Emby };
    Q_ENUM(Service)

    struct Parts {
        core::mode::ModeService& mode;
        core::account::AccountSessionService& session;
        const core::account::AccountClient& accountClient;
        core::account::AccountSignOutCoordinator& signOut;
        core::account::AccountServerChoice& serverChoice;
        platform::IExternalLinks& links;
    };

    // Everything in `parts` is owned by the composition root and outlives this.
    explicit SourceModeViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] bool onlyThisPc() const;
    [[nodiscard]] bool signInOffered() const;
    [[nodiscard]] bool accountShown() const;
    [[nodiscard]] bool signedIn() const;
    [[nodiscard]] bool signingIn() const;
    [[nodiscard]] bool accountOffline() const;
    [[nodiscard]] QString accountName() const;
    [[nodiscard]] QString accountPlan() const;
    [[nodiscard]] QString accountStatus() const;
    [[nodiscard]] bool accountStatusError() const;
    [[nodiscard]] bool canManageAccount() const;
    [[nodiscard]] QString signInError() const { return m_signInError; }
    [[nodiscard]] bool signingOut() const { return m_signingOut; }
    [[nodiscard]] bool customServer() const;
    [[nodiscard]] Service service() const;
    [[nodiscard]] QString serviceName() const;
    [[nodiscard]] QString serverName() const;
    [[nodiscard]] QString serverAddress() const;
    [[nodiscard]] bool checkingServer() const { return m_checkingServer; }

    // Checks the server at `address`, chooses it, then signs in to it. Each
    // reports through signInError and signInFinished like beginSignIn.
    Q_INVOKABLE void connectWithPassword(Service service, const QString& address, const QString& name,
                                         const QString& password);
    // With a key that stands for a name and password (Subsonic).
    Q_INVOKABLE void connectWithKey(Service service, const QString& address, const QString& key);
    // In the browser; only a compatible server can offer that.
    Q_INVOKABLE void connectInBrowser(const QString& address);
    // Goes back to the service built into the app (only while signed out).
    Q_INVOKABLE void useBuiltInServer();

    Q_INVOKABLE void setOnlyThisPc(bool only);

    // Asks the page for the built-in service's sign-in dialog (signInRequested).
    Q_INVOKABLE void requestSignIn();
    // Opens the browser sign-in (again, when one is waiting). Success
    // switches to Account mode and reports signInFinished.
    Q_INVOKABLE void beginSignIn();
    // Stops waiting for the browser.
    Q_INVOKABLE void cancelSignIn();
    Q_INVOKABLE void clearSignInError();

    Q_INVOKABLE void manageAccount();
    // Signs out; signingOut holds meanwhile. A sign-out that did not happen
    // leaves its message in accountStatus, which the next attempt clears.
    Q_INVOKABLE void signOut();

signals:
    void changed();
    void signInErrorChanged();
    void signInRequested();
    // A song was asked to play that this source only finds.
    void playbackSourceNeeded();
    // The sign-in finished and Account mode is active.
    void signInFinished();

private:
    enum class SignInMethod { Browser, Password, Key };

    struct ServerSignIn {
        Service service = Service::CompatibleServer;
        SignInMethod method = SignInMethod::Browser;
        QString name;
        QString password;
    };

    // Describes and chooses the server, then starts the sign-in.
    void startServerSignIn(const QString& address, const ServerSignIn& signIn);
    void continueAtServer(quint64 attempt, const core::account::AccountServer& server, const ServerSignIn& signIn);
    // Ends the newest attempt with what is missing from the form.
    void refuseSignIn(const QString& error);
    [[nodiscard]] static QString describeFailureText(const core::Failure& failure, Service service);
    // Reports a sign-in's outcome while `attempt` is still the newest.
    void watchSignIn(quint64 attempt, const QFuture<core::Result<void>>& outcome, SignInMethod method);
    void setCheckingServer(bool checking);
    void setSignInError(const QString& error);
    [[nodiscard]] QString signedInText() const;
    // The last sign-out did not happen, and the account is still there.
    [[nodiscard]] bool signOutFailed() const;
    // The message for the last failed sign-in or restore, while signed out.
    [[nodiscard]] std::optional<QString> failureText() const;

    core::mode::ModeService& m_mode;
    core::account::AccountSessionService& m_session;
    const core::account::AccountClient& m_accountClient;
    core::account::AccountSignOutCoordinator& m_signOut;
    core::account::AccountServerChoice& m_serverChoice;
    platform::IExternalLinks& m_links;

    bool m_signingOut = false;
    bool m_checkingServer = false;
    QString m_signOutError;
    QString m_signInError;
    // Each sign-in click gets a number; only the newest one reports.
    quint64 m_signInAttempt = 0;
};

} // namespace lmp::ui
