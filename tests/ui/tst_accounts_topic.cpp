#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/account/AccountServerChoice.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/addon/AddonStatusCheck.h"
#include "ui/addons/AddonsViewModel.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/motion/MotionEffects.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/settings/SettingsViewModel.h"
#include "ui/settings/SourceModeViewModel.h"
#include "ui/shell/AppRoot.h"
#include "ui/shell/ProfileViewModel.h"
#include "ui/shell/WindowChromeViewModel.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

using lmp::core::mode::SourceMode;
using lmp::test::ModeServiceFixture;
using lmp::ui::Route;

namespace {

constexpr char AccountsQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 900
    height: 800
    visible: true
    AccountsTopic {
        width: 820
    }
    ThisPcOnlyLabel {
        y: 640
        width: 240
        visible: App.source.onlyThisPc
    }
    Component.onCompleted: Motion.reduced = true
}
)";

constexpr char PlaybackSourceQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 1200
    height: 900
    visible: true
    PlaybackSourceDialog {}
    Component.onCompleted: Motion.reduced = true
}
)";

// The sign-in screen as Settings opens it.
constexpr char SignInQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 1200
    height: 900
    visible: true
    SignInDialog {
        id: signIn
    }
    Component.onCompleted: {
        Motion.reduced = true
        signIn.open()
    }
}
)";

// The visible item with this text.
QQuickItem* findText(QQuickItem* root, const QString& text)
{
    if (!root->isVisible()) {
        return nullptr;
    }
    if (root->property("text").toString() == text) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findText(child, text)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace

// The accounts in Settings, the sidebar's label while only this PC's music plays, and the
// dialogs that set up where songs play from.
class AccountsTopicTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void eachServiceSaysHowItIs();
    void oneAccountAtATime();
    void signInOpensWhereItWasAskedFor();
    void jellyfinConnectsInItsOwnWindow();
    void anEndedSubsonicTrialIsNamed();
    void aServerThatTakesKeysSaysSo();
    void theLabelTurnsOnlyThisPcOff();
    void playbackSetupReleasesEachDialogOnClose();
    void theSignInScreenGoesOnWithoutAnAccount();

private:
    void show(const char* qml);
    [[nodiscard]] QQuickItem* find(const QString& text) { return findText(m_window->contentItem(), text); }
    void click(const QString& text)
    {
        QTRY_VERIFY(find(text));
        // What just appeared takes clicks once it has been laid out and drawn.
        m_window->grabWindow();
        const QQuickItem* item = find(text);
        const QPointF centre = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centre.toPoint());
    }

    lmp::ui::MotionEffects m_effects;
    lmp::ui::WindowChromeViewModel m_chrome{nullptr};
    std::unique_ptr<ModeServiceFixture> m_modes;
    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::account::LocalAccountSignOut> m_signOut;
    std::unique_ptr<lmp::core::account::AccountServerChoice> m_serverChoice;
    std::unique_ptr<lmp::core::addon::AddonStatusCheck> m_status;
    std::unique_ptr<lmp::ui::Navigator> m_navigator;
    std::unique_ptr<lmp::ui::AddonsViewModel> m_addons;
    std::unique_ptr<lmp::ui::SourceModeViewModel> m_source;
    std::unique_ptr<lmp::ui::ProfileViewModel> m_profile;
    std::unique_ptr<lmp::ui::SettingsViewModel> m_settings;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

void AccountsTopicTest::init()
{
    QTest::failOnWarning(QRegularExpression(QStringLiteral("^qrc:|TypeError|ReferenceError")));
    m_modes = std::make_unique<ModeServiceFixture>();
    m_modes->modes.start();
    auto& session = m_modes->session;
    m_signOut = std::make_unique<lmp::core::account::LocalAccountSignOut>(session.service);
    m_serverChoice = std::make_unique<lmp::core::account::AccountServerChoice>(
        lmp::core::account::AccountServerChoice::Dependencies{.client = session.client,
                                                              .session = session.service,
                                                              .mode = m_modes->modes,
                                                              .settings = session.settings});
    m_status = std::make_unique<lmp::core::addon::AddonStatusCheck>(
        lmp::core::addon::AddonStatusCheck::Dependencies{m_modes->addons, m_modes->addonClient});
    m_navigator = std::make_unique<lmp::ui::Navigator>();
    m_addons = std::make_unique<lmp::ui::AddonsViewModel>(
        lmp::ui::AddonsViewModel::Parts{m_modes->modes, m_modes->addons, *m_status});
    m_source = std::make_unique<lmp::ui::SourceModeViewModel>(
        lmp::ui::SourceModeViewModel::Parts{.mode = m_modes->modes,
                                            .session = session.service,
                                            .accountClient = session.client,
                                            .signOut = *m_signOut,
                                            .serverChoice = *m_serverChoice,
                                            .links = session.links});
    m_profile = std::make_unique<lmp::ui::ProfileViewModel>(
        lmp::ui::ProfileViewModel::Parts{.settings = session.settings,
                                         .mode = m_modes->modes,
                                         .session = session.service,
                                         .signOut = *m_signOut,
                                         .navigator = *m_navigator});
    m_player = std::make_unique<PlayerFixture>();
    QVERIFY(m_player->ok());
    m_controller = m_player->makeController();
    m_settings = std::make_unique<lmp::ui::SettingsViewModel>(m_player->settings, *m_controller, m_modes->modes);
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.windowChrome = &m_chrome,
                                                                        .navigator = m_navigator.get(),
                                                                        .settings = m_settings.get(),
                                                                        .addons = m_addons.get(),
                                                                        .source = m_source.get(),
                                                                        .profile = m_profile.get(),
                                                                        .effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
}

void AccountsTopicTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_settings.reset();
    m_controller.reset();
    m_player.reset();
    m_profile.reset();
    m_source.reset();
    m_addons.reset();
    m_navigator.reset();
    m_status.reset();
    m_serverChoice.reset();
    m_signOut.reset();
    m_modes.reset();
}

void AccountsTopicTest::show(const char* qml)
{
    m_engine = std::make_unique<QQmlEngine>();
    m_engine->addImageProvider(QString(lmp::ui::PlaceholderArtImageProvider::ProviderId),
                               std::make_unique<lmp::ui::PlaceholderArtImageProvider>().release());
    QQmlComponent component(m_engine.get());
    component.setData(qml, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void AccountsTopicTest::eachServiceSaysHowItIs()
{
    show(AccountsQml);
    QVERIFY(find(QStringLiteral("Last Music")));
    QVERIFY(find(QStringLiteral("Other server")));
    QVERIFY(find(QStringLiteral("Jellyfin")));
    QVERIFY(find(QStringLiteral("Subsonic")));
    QVERIFY(find(QStringLiteral("Emby")));
    QVERIFY(find(QStringLiteral("Sign in"))->isEnabled());
    QVERIFY(find(QStringLiteral("Display name")));
}

void AccountsTopicTest::oneAccountAtATime()
{
    show(AccountsQml);
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QTRY_VERIFY(find(QStringLiteral("Name owner-a")));
    QVERIFY(find(QStringLiteral("Magneto Account")));
    QVERIFY(!find(QStringLiteral("Last Music")));
    QVERIFY(!find(QStringLiteral("Display name")));
    QVERIFY(find(QStringLiteral("Sign out first to switch")));
    QVERIFY(!find(QStringLiteral("Connect"))->isEnabled());

    // Signing out asks first.
    click(QStringLiteral("Sign out"));
    QTRY_VERIFY(find(QStringLiteral("Your synced library will require signing in again on this device.")));
    QVERIFY(m_source->signedIn());
}

void AccountsTopicTest::signInOpensWhereItWasAskedFor()
{
    show(AccountsQml);
    click(QStringLiteral("Sign in"));
    QTRY_VERIFY(find(QStringLiteral("Continue with Magneto Account")));
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!find(QStringLiteral("Continue with Magneto Account")));

    // The first row with a server.
    click(QStringLiteral("Connect"));
    QTRY_VERIFY(find(QStringLiteral("Connect Jellyfin")));
    QVERIFY(!find(QStringLiteral("Use an API key")));
}

void AccountsTopicTest::jellyfinConnectsInItsOwnWindow()
{
    auto& transport = m_modes->session.transport;
    show(AccountsQml);
    click(QStringLiteral("Connect"));
    QTRY_VERIFY(find(QStringLiteral("Connect Jellyfin")));
    const auto type = [this](const QString& text) {
        for (const QChar letter : text) {
            QTest::keyClick(m_window.get(), letter.toLatin1());
        }
        QTest::keyClick(m_window.get(), Qt::Key_Tab);
    };
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    QTRY_VERIFY(m_window->activeFocusItem() && m_window->activeFocusItem()->property("placeholderText").isValid());
    type(QStringLiteral("music.example.com"));
    type(QStringLiteral("ada"));
    for (const QChar letter : QStringLiteral("wrong")) {
        QTest::keyClick(m_window.get(), letter.toLatin1());
    }

    const auto server = lmp::test::FakeHttpTransport::ok(R"({"ProductName":"Jellyfin Server","ServerName":"Den"})");
    const QString signInPath = QStringLiteral("/Users/AuthenticateByName");
    transport.script(QStringLiteral("/System/Info/Public"), server);
    transport.script(signInPath, lmp::test::FakeHttpTransport::failed(lmp::core::FailureKind::Unauthorized, 401));
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(find(QStringLiteral("The name or password is wrong.")));
    QCOMPARE(transport.requests.last().body, QByteArray(R"({"Pw":"wrong","Username":"ada"})"));

    transport.script(QStringLiteral("/System/Info/Public"), server);
    transport.script(signInPath, lmp::test::FakeHttpTransport::ok(R"({"AccessToken":"t","User":{"Id":"u"}})"));
    transport.script(QStringLiteral("/Users/Me"), lmp::test::FakeHttpTransport::ok(R"({"Id":"u","Name":"ada"})"));
    m_source->connectWithPassword(lmp::ui::SourceModeViewModel::Service::Jellyfin, QStringLiteral("music.example.com"),
                                  QStringLiteral("ada"), QStringLiteral("right"));
    QTRY_VERIFY(!find(QStringLiteral("Connect Jellyfin")));
    QTRY_VERIFY(find(QStringLiteral("music.example.com · ada")));
    QVERIFY(find(QStringLiteral("Disconnect first to switch")));
    for (const auto& request : std::as_const(transport.requests)) {
        QCOMPARE(request.url.host(), QStringLiteral("music.example.com"));
    }
}

void AccountsTopicTest::anEndedSubsonicTrialIsNamed()
{
    auto& transport = m_modes->session.transport;
    const auto refusal = lmp::test::FakeHttpTransport::ok(
        R"({"subsonic-response":{"status":"failed","version":"1.16.1","error":{"code":60}}})");
    // Once to see what the server is, once to sign in.
    transport.script(QStringLiteral("/rest/ping.view"), refusal);
    transport.script(QStringLiteral("/rest/ping.view"), refusal);

    m_source->connectWithPassword(lmp::ui::SourceModeViewModel::Service::Subsonic, QStringLiteral("songs.example.com"),
                                  QStringLiteral("ada"), QStringLiteral("right"));

    QTRY_COMPARE(m_source->signInError(), QStringLiteral("This server's Subsonic trial has ended."));
    QVERIFY(!m_source->signedIn());
}

void AccountsTopicTest::aServerThatTakesKeysSaysSo()
{
    auto& transport = m_modes->session.transport;
    const auto refusal = lmp::test::FakeHttpTransport::ok(
        R"({"subsonic-response":{"status":"failed","version":"1.16.1","error":{"code":40}}})");
    transport.script(QStringLiteral("/rest/ping.view"), refusal);
    transport.script(QStringLiteral("/rest/ping.view"), refusal);
    transport.script(
        QStringLiteral("/rest/getOpenSubsonicExtensions.view"),
        lmp::test::FakeHttpTransport::ok(
            R"({"subsonic-response":{"status":"ok","version":"1.16.1","openSubsonicExtensions":[{"name":"apiKeyAuthentication","versions":[1]}]}})"));

    m_source->connectWithPassword(lmp::ui::SourceModeViewModel::Service::Subsonic, QStringLiteral("songs.example.com"),
                                  QStringLiteral("ada"), QStringLiteral("right"));

    QTRY_COMPARE(m_source->signInError(), QStringLiteral("That didn't work. This server may need an API key instead."));
    QVERIFY(!m_source->signedIn());
}

void AccountsTopicTest::theLabelTurnsOnlyThisPcOff()
{
    m_modes->modes.setOnlyThisPc(true);
    show(AccountsQml);
    QVERIFY(m_source->onlyThisPc());
    QVERIFY(find(QStringLiteral("This PC only")));
    click(QStringLiteral("Turn off"));
    QTRY_VERIFY(!find(QStringLiteral("This PC only")));
    QCOMPARE(m_modes->modes.mode(), SourceMode::Addons);
}

void AccountsTopicTest::playbackSetupReleasesEachDialogOnClose()
{
    m_modes->modes.setOnlyThisPc(false);
    show(PlaybackSourceQml);

    // A second request must create a fresh dialog after the first one closed.
    for (int visit = 0; visit < 2; ++visit) {
        emit m_source->playbackSourceNeeded();
        click(QStringLiteral("Add a playback addon"));
        QTRY_VERIFY(find(QStringLiteral("Continue")));
        const QPointer<QQuickItem> addonButton = find(QStringLiteral("Continue"));
        QTest::keyClick(m_window.get(), Qt::Key_Escape);
        QTRY_VERIFY(addonButton.isNull());

        emit m_source->playbackSourceNeeded();
        click(QStringLiteral("Sign in"));
        QTRY_VERIFY(find(QStringLiteral("Continue without an account")));
        const QPointer<QQuickItem> signInButton = find(QStringLiteral("Continue without an account"));
        QTest::keyClick(m_window.get(), Qt::Key_Escape);
        QTRY_VERIFY(signInButton.isNull());
    }
}

void AccountsTopicTest::theSignInScreenGoesOnWithoutAnAccount()
{
    show(SignInQml);
    QTRY_VERIFY(find(QStringLiteral("Continue with Magneto Account")));
    // That way in has its own row in Settings.
    QVERIFY(!find(QStringLiteral("Sign in with your own server")));
    click(QStringLiteral("Continue without an account"));
    QTRY_VERIFY(!find(QStringLiteral("Continue with Magneto Account")));
    QVERIFY(!m_source->signedIn());
}

QTEST_MAIN(AccountsTopicTest)
#include "tst_accounts_topic.moc"
