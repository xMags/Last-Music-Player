#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QVariantMap>

#include <memory>

#include "../core/ModeServiceFixture.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/async/Result.h"
#include "core/mode/SourceMode.h"
#include "core/net/UserMessages.h"
#include "core/account/AccountServerChoice.h"
#include "core/addon/AddonStatusCheck.h"
#include "ui/addons/AddonsViewModel.h"
#include "ui/settings/SourceModeViewModel.h"

using lmp::core::FailureKind;
using lmp::core::mode::SourceMode;
using lmp::test::AccountSessionFixture;
using lmp::test::FakeHttpTransport;
using lmp::test::kProfilePath;
using lmp::test::kTokenPath;
using lmp::ui::SourceModeViewModel;

// The music source cards, account block and sign-in, over a fake network and
// credential store.
class SourceModeViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void cardsShowTheStartState();
    void theCardInUseTurnsOffWhereAddonsAreOffered();
    void addonsPauseForEveryOtherSource();
    void anUnknownSourceChangesNothing();
    void accountWithoutSessionAsksForSignIn();
    void signInSwitchesToAccount();
    void signOutReturnsToOffline();
    void cancelledSignInShowsNoError();
    void failedSignInShowsWhy();
    void refreshesTheChosenServerAtStart();

private:
    [[nodiscard]] QVariantMap card(int index) const { return m_model->cards().at(index).toMap(); }
    void start(bool addonsOffered);
    [[nodiscard]] bool signIn(const QString& owner);

    std::unique_ptr<lmp::test::ModeServiceFixture> m_fixture;
    std::unique_ptr<lmp::core::account::LocalAccountSignOut> m_signOut;
    std::unique_ptr<lmp::core::account::AccountServerChoice> m_serverChoice;
    std::unique_ptr<SourceModeViewModel> m_model;
};

void SourceModeViewModelTest::init()
{
    start(false);
}

void SourceModeViewModelTest::start(bool addonsOffered)
{
    cleanup();
    m_fixture = std::make_unique<lmp::test::ModeServiceFixture>(addonsOffered);
    m_fixture->modes.start();
    m_signOut = std::make_unique<lmp::core::account::LocalAccountSignOut>(m_fixture->session.service);
    m_serverChoice = std::make_unique<lmp::core::account::AccountServerChoice>(
        lmp::core::account::AccountServerChoice::Dependencies{.client = m_fixture->session.client,
                                                              .session = m_fixture->session.service,
                                                              .mode = m_fixture->modes,
                                                              .settings = m_fixture->session.settings});
    m_serverChoice->start();
    m_model = std::make_unique<SourceModeViewModel>(SourceModeViewModel::Parts{
        .mode = m_fixture->modes,
        .session = m_fixture->session.service,
        .accountClient = m_fixture->session.client,
        .signOut = *m_signOut,
        .serverChoice = *m_serverChoice,
        .links = m_fixture->session.links,
        .library = nullptr,
    });
}

void SourceModeViewModelTest::cleanup()
{
    m_model.reset();
    m_serverChoice.reset();
    m_signOut.reset();
    m_fixture.reset();
}

bool SourceModeViewModelTest::signIn(const QString& owner)
{
    QSignalSpy finished(m_model.get(), &SourceModeViewModel::signInFinished);
    m_fixture->session.transport.script(kTokenPath, AccountSessionFixture::tokenAnswer(QStringLiteral("bearer-") + owner));
    m_fixture->session.transport.script(kProfilePath, AccountSessionFixture::profileAnswer(owner));
    m_model->beginSignIn();
    return m_fixture->session.returnFromBrowser("code-" + owner.toUtf8())
        && QTest::qWaitFor([&finished]() { return finished.count() == 1; }, 3000);
}

void SourceModeViewModelTest::cardsShowTheStartState()
{
    QCOMPARE(m_model->mode(), QStringLiteral("LocalOnly"));
    QCOMPARE(m_model->cards().size(), 2);

    const QVariantMap offline = card(0);
    QCOMPARE(offline.value(QStringLiteral("mode")).toString(), QStringLiteral("LocalOnly"));
    QVERIFY(offline.value(QStringLiteral("selected")).toBool());
    QCOMPARE(offline.value(QStringLiteral("badge")).toString(), QStringLiteral("ACTIVE"));

    const QVariantMap account = card(1);
    QCOMPARE(account.value(QStringLiteral("mode")).toString(), QStringLiteral("Account"));
    QVERIFY(account.value(QStringLiteral("enabled")).toBool());
    QCOMPARE(account.value(QStringLiteral("badge")).toString(), QStringLiteral("SET UP"));
    QCOMPARE(account.value(QStringLiteral("status")).toString(), QStringLiteral("Not signed in"));

    QVERIFY(!m_model->accountShown());
}

void SourceModeViewModelTest::theCardInUseTurnsOffWhereAddonsAreOffered()
{
    // Without addons there is nothing to turn it off for.
    QVERIFY(!card(0).value(QStringLiteral("canTurnOff")).toBool());
    m_model->choose(QStringLiteral("LocalOnly"));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::LocalOnly);

    start(true);
    QVERIFY(card(0).value(QStringLiteral("canTurnOff")).toBool());
    m_model->choose(QStringLiteral("LocalOnly"));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Addons);
    QCOMPARE(m_model->cards().size(), 2);
    for (int index = 0; index < 2; ++index) {
        QVERIFY(!card(index).value(QStringLiteral("selected")).toBool());
    }
    QVERIFY(m_model->libraryOnThisPc());

    // A connected account ends with signing out, not with its card.
    QVERIFY(signIn(QStringLiteral("owner-a")));
    m_model->choose(QStringLiteral("Account"));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Account);
}

void SourceModeViewModelTest::addonsPauseForEveryOtherSource()
{
    start(true);
    lmp::core::addon::AddonStatusCheck status({m_fixture->addons, m_fixture->addonClient});
    lmp::ui::AddonsViewModel addons({m_fixture->modes, m_fixture->addons, status});
    QVERIFY(addons.paused());
    QVERIFY(!addons.melometaOn());
    QCOMPARE(addons.pausedTitle(), QStringLiteral("Paused while Offline is in use"));
    addons.setMelometaOn(false);

    // The switch did nothing while paused.
    m_model->choose(QStringLiteral("LocalOnly"));
    QVERIFY(!addons.paused());
    QVERIFY(addons.melometaOn());
    QVERIFY(addons.radiometaOn());
    addons.setMelometaOn(false);
    QVERIFY(!addons.melometaOn());
    QVERIFY(addons.radiometaOn());
    addons.setRadiometaOn(false);
    QVERIFY(!addons.radiometaOn());
    addons.setRadiometaOn(true);
    addons.setMelometaOn(true);

    QVERIFY(signIn(QStringLiteral("owner-a")));
    QVERIFY(!addons.melometaOn());
    QVERIFY(!addons.radiometaOn());
    QCOMPARE(addons.pausedTitle(), QStringLiteral("Paused while you're signed in"));
    QVERIFY(addons.radiometaPaused());
    QVERIFY(!addons.pausedText().contains(QStringLiteral("Radiometa")));

    // Beside a server the user chose, Radiometa goes on.
    m_fixture->modes.setAccountServerFeatures(QStringList{QStringLiteral("catalog")});
    QVERIFY(addons.paused());
    QVERIFY(!addons.radiometaPaused());
    QVERIFY(addons.radiometaOn());
    QVERIFY(addons.pausedText().contains(QStringLiteral("Radiometa")));
    addons.setRadiometaOn(false);
    QVERIFY(!addons.radiometaOn());
    addons.setRadiometaOn(true);
    m_model->signOut();
    QTRY_VERIFY(addons.melometaOn());
    QCOMPARE(addons.pausedTitle(), QString());
    QCOMPARE(addons.pausedText(), QString());
}

void SourceModeViewModelTest::anUnknownSourceChangesNothing()
{
    m_model->choose(QStringLiteral("Nonsense"));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::LocalOnly);
    // The retired API key mode is unknown too.
    m_model->choose(QStringLiteral("ApiKey"));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::LocalOnly);
}

void SourceModeViewModelTest::accountWithoutSessionAsksForSignIn()
{
    QSignalSpy requested(m_model.get(), &SourceModeViewModel::signInRequested);
    m_model->choose(QStringLiteral("Account"));
    QCOMPARE(requested.count(), 1);
    QCOMPARE(m_fixture->modes.mode(), SourceMode::LocalOnly);
}

void SourceModeViewModelTest::signInSwitchesToAccount()
{
    QVERIFY(signIn(QStringLiteral("owner-a")));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Account);
    QVERIFY(m_model->accountShown());
    QVERIFY(m_model->signedIn());
    QCOMPARE(m_model->accountName(), QStringLiteral("Name owner-a"));
    QCOMPARE(m_model->accountUsername(), QStringLiteral("@user"));
    QCOMPARE(m_model->accountPlan(), QStringLiteral("Test"));
    QCOMPARE(m_model->accountStatus(), QStringLiteral("Connected"));
    QVERIFY(!m_model->accountStatusError());
    QCOMPARE(m_model->signInError(), QString());

    const QVariantMap account = card(1);
    QCOMPARE(account.value(QStringLiteral("badge")).toString(), QStringLiteral("ACTIVE"));
    QCOMPARE(account.value(QStringLiteral("status")).toString(), QStringLiteral("Signed in as @user"));
    // The browser was asked to open the service's sign-in page, nothing else.
    QCOMPARE(m_fixture->session.links.opened.size(), 1);
}

void SourceModeViewModelTest::signOutReturnsToOffline()
{
    QVERIFY(signIn(QStringLiteral("owner-a")));
    m_model->signOut();
    QVERIFY(QTest::qWaitFor([this]() { return m_fixture->modes.mode() == SourceMode::LocalOnly; }, 3000));
    QVERIFY(!m_model->signedIn());
    QVERIFY(!m_model->accountShown());
    QCOMPARE(m_fixture->session.storedSession(), QStringLiteral("<none>"));
    QCOMPARE(card(1).value(QStringLiteral("badge")).toString(), QStringLiteral("SET UP"));
}

void SourceModeViewModelTest::cancelledSignInShowsNoError()
{
    m_model->beginSignIn();
    QVERIFY(QTest::qWaitFor([this]() { return m_model->signingIn(); }, 3000));
    m_model->cancelSignIn();
    QVERIFY(QTest::qWaitFor([this]() { return !m_model->signingIn(); }, 3000));
    QCOMPARE(m_model->signInError(), QString());
    QCOMPARE(m_fixture->modes.mode(), SourceMode::LocalOnly);
}

void SourceModeViewModelTest::failedSignInShowsWhy()
{
    m_fixture->session.transport.script(kTokenPath, FakeHttpTransport::failed(FailureKind::Server, 400));
    m_model->beginSignIn();
    QVERIFY(m_fixture->session.returnFromBrowser("code-x"));
    QTRY_VERIFY_WITH_TIMEOUT(!m_model->signInError().isEmpty(), 3000);
    QCOMPARE(m_model->signInError(), lmp::core::net::userMessageText(lmp::core::net::UserMessage::SignInFailed));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::LocalOnly);
    QVERIFY(m_model->accountStatusError());

    m_model->clearSignInError();
    QCOMPARE(m_model->signInError(), QString());
}

// A server chosen before it offered more is asked again at start, and what it
// offers now applies without signing in again.
void SourceModeViewModelTest::refreshesTheChosenServerAtStart()
{
    using lmp::core::account::AccountServer;
    using lmp::core::account::AccountServerChoice;
    AccountServer chosen;
    chosen.origin = QStringLiteral("http://192.168.1.20:4810");
    chosen.name = QStringLiteral("Home Media");
    chosen.browserSignIn = true;
    m_fixture->session.settings.setString(lmp::core::settings::keys::AccountServer,
                                          lmp::core::account::serializeAccountServer(chosen));
    m_fixture->session.transport.script(
        QStringLiteral("/v1/server"),
        FakeHttpTransport::ok(R"({"name":"Home Media","signIn":{"browser":true},"features":["catalog"]})"));

    AccountServerChoice choice({.client = m_fixture->session.client,
                                .session = m_fixture->session.service,
                                .mode = m_fixture->modes,
                                .settings = m_fixture->session.settings});
    choice.start();
    QVERIFY(choice.server().has_value());
    QVERIFY(QTest::qWaitFor([&choice] { return choice.server() && !choice.server()->features.isEmpty(); }, 3000));
    QCOMPARE(choice.server()->features, QStringList{QStringLiteral("catalog")});
    // Kept for the next start.
    const std::optional<AccountServer> stored = lmp::core::account::deserializeAccountServer(
        m_fixture->session.settings.string(lmp::core::settings::keys::AccountServer));
    QVERIFY(stored.has_value());
    QCOMPARE(stored->features, QStringList{QStringLiteral("catalog")});

    // An unreachable server keeps what was stored.
    m_fixture->session.transport.script(QStringLiteral("/v1/server"),
                                        FakeHttpTransport::failed(FailureKind::Network));
    choice.refresh();
    QTest::qWait(50);
    QCOMPARE(choice.server()->features, QStringList{QStringLiteral("catalog")});
}

QTEST_MAIN(SourceModeViewModelTest)
#include "tst_source_mode_view_model.moc"
