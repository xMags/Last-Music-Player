#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include <memory>

#include "../core/ModeServiceFixture.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/async/Result.h"
#include "core/db/LibraryQueries.h"
#include "core/db/TrackRepository.h"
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

// Where the music comes from: the account with its sign-in, the files, and the
// switch that leaves only those, over a fake network and credential store.
class SourceModeViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void nobodyIsSignedInAtTheStart();
    void onlyThisPcPausesTheAccount();
    void addonsPauseForEveryOtherSource();
    void aRequestOpensTheSignIn();
    void signInSwitchesToAccount();
    void signInTurnsOnlyThisPcOff();
    void signOutReturnsToTheAddons();
    void countsTheSongsOnThisPc();
    void cancelledSignInShowsNoError();
    void failedSignInShowsWhy();
    void refreshesTheChosenServerAtStart();

private:
    [[nodiscard]] bool signIn(const QString& owner);

    std::unique_ptr<lmp::test::ModeServiceFixture> m_fixture;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_library;
    std::unique_ptr<lmp::core::account::LocalAccountSignOut> m_signOut;
    std::unique_ptr<lmp::core::account::AccountServerChoice> m_serverChoice;
    std::unique_ptr<SourceModeViewModel> m_model;
};

void SourceModeViewModelTest::init()
{
    m_fixture = std::make_unique<lmp::test::ModeServiceFixture>();
    m_fixture->modes.start();
    m_fixture->modes.setOnlyThisPc(false);
    m_library = std::make_unique<lmp::core::db::LibraryQueries>(m_fixture->library.database());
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
        .library = m_library.get(),
    });
}

void SourceModeViewModelTest::cleanup()
{
    m_model.reset();
    m_serverChoice.reset();
    m_signOut.reset();
    m_library.reset();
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

void SourceModeViewModelTest::nobodyIsSignedInAtTheStart()
{
    QVERIFY(m_model->signInOffered());
    QVERIFY(!m_model->onlyThisPc());
    QVERIFY(!m_model->accountShown());
    QCOMPARE(m_model->accountStatus(), QStringLiteral("Not signed in"));
    QVERIFY(!m_model->accountStatusError());
}

void SourceModeViewModelTest::onlyThisPcPausesTheAccount()
{
    QVERIFY(signIn(QStringLiteral("owner-a")));
    m_model->setOnlyThisPc(true);
    QVERIFY(m_model->onlyThisPc());
    QCOMPARE(m_fixture->modes.mode(), SourceMode::LocalOnly);
    // Still signed in, only not in use.
    QVERIFY(m_model->signedIn());
    QVERIFY(!m_model->accountShown());
    QCOMPARE(m_model->accountStatus(), QStringLiteral("Paused"));

    m_model->setOnlyThisPc(false);
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Account);
    QCOMPARE(m_model->accountStatus(), QStringLiteral("Signed in as user"));
}

void SourceModeViewModelTest::addonsPauseForEveryOtherSource()
{
    lmp::core::addon::AddonStatusCheck status({m_fixture->addons, m_fixture->addonClient});
    lmp::ui::AddonsViewModel addons({m_fixture->modes, m_fixture->addons, status});
    m_model->setOnlyThisPc(true);
    QVERIFY(addons.paused());
    QVERIFY(!addons.melometaOn());
    QCOMPARE(addons.pausedTitle(), QStringLiteral("Paused while only this PC's music plays"));
    addons.setMelometaOn(false);

    // The switch did nothing while paused.
    m_model->setOnlyThisPc(false);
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
    QCOMPARE(addons.summary(), addons.pausedTitle());
    QVERIFY(addons.radiometaPaused());
    QVERIFY(!addons.anyOn());
    QVERIFY(!addons.pausedText().contains(QStringLiteral("Radiometa")));

    // Beside a server the user chose, Radiometa goes on.
    m_fixture->modes.setAccountServerFeatures(QStringList{QStringLiteral("catalog")});
    QVERIFY(addons.paused());
    QVERIFY(!addons.radiometaPaused());
    QVERIFY(addons.radiometaOn());
    QVERIFY(addons.pausedText().contains(QStringLiteral("Radiometa")));
    QCOMPARE(addons.summary(), QStringLiteral("Only Radiometa while you're signed in"));
    QVERIFY(addons.anyOn());
    addons.setRadiometaOn(false);
    QVERIFY(!addons.radiometaOn());
    addons.setRadiometaOn(true);
    m_model->signOut();
    QTRY_VERIFY(addons.melometaOn());
    QCOMPARE(addons.pausedTitle(), QString());
    QCOMPARE(addons.pausedText(), QString());
}

void SourceModeViewModelTest::aRequestOpensTheSignIn()
{
    QSignalSpy requested(m_model.get(), &SourceModeViewModel::signInRequested);
    m_model->requestSignIn();
    QCOMPARE(requested.count(), 1);
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Addons);
}

void SourceModeViewModelTest::signInSwitchesToAccount()
{
    QVERIFY(signIn(QStringLiteral("owner-a")));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Account);
    QVERIFY(m_model->accountShown());
    QVERIFY(m_model->signedIn());
    QCOMPARE(m_model->accountName(), QStringLiteral("Name owner-a"));
    QCOMPARE(m_model->accountPlan(), QStringLiteral("Test"));
    QCOMPARE(m_model->accountStatus(), QStringLiteral("Signed in as user"));
    QVERIFY(!m_model->accountStatusError());
    QCOMPARE(m_model->signInError(), QString());

    // The browser was asked to open the service's sign-in page, nothing else.
    QCOMPARE(m_fixture->session.links.opened.size(), 1);
}

void SourceModeViewModelTest::signInTurnsOnlyThisPcOff()
{
    m_model->setOnlyThisPc(true);
    QVERIFY(signIn(QStringLiteral("owner-a")));
    QVERIFY(!m_model->onlyThisPc());
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Account);
}

void SourceModeViewModelTest::countsTheSongsOnThisPc()
{
    QCOMPARE(m_model->filesStatus(), QStringLiteral("No songs yet"));
    lmp::core::db::TrackRepository tracks(m_fixture->library.database());
    lmp::core::Track song;
    song.title = QStringLiteral("Song");
    QVERIFY(tracks.upsertLocalTrack(song, QStringLiteral("local|song")).isOk());

    QSignalSpy counted(m_model.get(), &SourceModeViewModel::songsOnThisPcChanged);
    m_model->countSongs();
    m_model->countSongs();
    QCOMPARE(counted.count(), 1);
    QCOMPARE(m_model->songsOnThisPc(), 1);

    // The files are the same whoever is signed in.
    QVERIFY(signIn(QStringLiteral("owner-a")));
    m_model->countSongs();
    QCOMPARE(m_model->songsOnThisPc(), 1);
}

void SourceModeViewModelTest::signOutReturnsToTheAddons()
{
    QVERIFY(signIn(QStringLiteral("owner-a")));
    m_model->signOut();
    QVERIFY(QTest::qWaitFor([this]() { return m_fixture->modes.mode() == SourceMode::Addons; }, 3000));
    QVERIFY(!m_model->signedIn());
    QVERIFY(!m_model->accountShown());
    QCOMPARE(m_fixture->session.storedSession(), QStringLiteral("<none>"));
    QCOMPARE(m_model->accountStatus(), QStringLiteral("Not signed in"));
}

void SourceModeViewModelTest::cancelledSignInShowsNoError()
{
    m_model->beginSignIn();
    QVERIFY(QTest::qWaitFor([this]() { return m_model->signingIn(); }, 3000));
    QCOMPARE(m_model->accountStatus(), QStringLiteral("Waiting for browser sign-in..."));
    m_model->cancelSignIn();
    QVERIFY(QTest::qWaitFor([this]() { return !m_model->signingIn(); }, 3000));
    QCOMPARE(m_model->signInError(), QString());
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Addons);
}

void SourceModeViewModelTest::failedSignInShowsWhy()
{
    m_fixture->session.transport.script(kTokenPath, FakeHttpTransport::failed(FailureKind::Server, 400));
    m_model->beginSignIn();
    QVERIFY(m_fixture->session.returnFromBrowser("code-x"));
    QTRY_VERIFY_WITH_TIMEOUT(!m_model->signInError().isEmpty(), 3000);
    QCOMPARE(m_model->signInError(), lmp::core::net::userMessageText(lmp::core::net::UserMessage::SignInFailed));
    QCOMPARE(m_fixture->modes.mode(), SourceMode::Addons);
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
