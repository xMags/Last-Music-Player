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
#include "core/account/AccountServerChoice.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/addon/AddonStatusCheck.h"
#include "core/db/LibraryQueries.h"
#include "core/mode/SourceChoice.h"
#include "ui/addons/AddonsViewModel.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/motion/MotionEffects.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/settings/FirstRunViewModel.h"
#include "ui/settings/SourceModeViewModel.h"
#include "ui/shell/AppRoot.h"
#include "ui/shell/ProfileViewModel.h"
#include "ui/shell/WindowChromeViewModel.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

using lmp::core::mode::SourceMode;
using lmp::test::ModeServiceFixture;
using lmp::ui::Route;

namespace {

constexpr char SourcesQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 900
    height: 700
    visible: true
    signal filesRequested()
    MusicSources {
        width: 820
        onFilesRequested: Window.window.filesRequested()
    }
    ThisPcOnlyLabel {
        y: 500
        width: 240
        visible: App.source.onlyThisPc
    }
    Component.onCompleted: Motion.reduced = true
}
)";

constexpr char FirstStartQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 1200
    height: 900
    visible: true
    FirstRunPage {
        anchors.fill: parent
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

// The cards of Settings that say where the music comes from, the sidebar's
// label while only this PC's music plays, and the page of the first start.
class MusicSourcesTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void eachCardSaysHowItsSourceIs();
    void theCardsLeadToTheirSources();
    void theLabelTurnsOnlyThisPcOff();
    void theFirstStartGoesOnWithoutAnAccount();
    void playbackSetupReleasesEachDialogOnClose();
    void theSignInScreenGoesOnWithoutAnAccount();

private:
    void show(const char* qml);
    [[nodiscard]] QQuickItem* find(const QString& text) { return findText(m_window->contentItem(), text); }
    void click(const QString& text)
    {
        QTRY_VERIFY(find(text));
        const QQuickItem* item = find(text);
        const QPointF centre = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centre.toPoint());
    }

    lmp::ui::MotionEffects m_effects;
    lmp::ui::WindowChromeViewModel m_chrome{nullptr};
    std::unique_ptr<ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_library;
    std::unique_ptr<lmp::core::account::LocalAccountSignOut> m_signOut;
    std::unique_ptr<lmp::core::account::AccountServerChoice> m_serverChoice;
    std::unique_ptr<lmp::core::addon::AddonStatusCheck> m_status;
    std::unique_ptr<lmp::ui::Navigator> m_navigator;
    std::unique_ptr<lmp::ui::AddonsViewModel> m_addons;
    std::unique_ptr<lmp::ui::SourceModeViewModel> m_source;
    std::unique_ptr<lmp::ui::ProfileViewModel> m_profile;
    std::unique_ptr<lmp::ui::FirstRunViewModel> m_firstRun;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

void MusicSourcesTest::init()
{
    QTest::failOnWarning(QRegularExpression(QStringLiteral("^qrc:|TypeError|ReferenceError")));
    m_modes = std::make_unique<ModeServiceFixture>();
    m_modes->modes.start();
    m_library = std::make_unique<lmp::core::db::LibraryQueries>(m_modes->library.database());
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
                                            .links = session.links,
                                            .library = m_library.get()});
    m_profile = std::make_unique<lmp::ui::ProfileViewModel>(
        lmp::ui::ProfileViewModel::Parts{.settings = session.settings,
                                         .mode = m_modes->modes,
                                         .session = session.service,
                                         .signOut = *m_signOut,
                                         .navigator = *m_navigator});
    m_firstRun = std::make_unique<lmp::ui::FirstRunViewModel>(
        lmp::ui::FirstRunViewModel::Parts{.settings = session.settings, .mode = m_modes->modes});
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.windowChrome = &m_chrome,
                                                                        .navigator = m_navigator.get(),
                                                                        .addons = m_addons.get(),
                                                                        .source = m_source.get(),
                                                                        .firstRun = m_firstRun.get(),
                                                                        .profile = m_profile.get(),
                                                                        .effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
}

void MusicSourcesTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_firstRun.reset();
    m_profile.reset();
    m_source.reset();
    m_addons.reset();
    m_navigator.reset();
    m_status.reset();
    m_serverChoice.reset();
    m_signOut.reset();
    m_library.reset();
    m_modes.reset();
}

void MusicSourcesTest::show(const char* qml)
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

void MusicSourcesTest::eachCardSaysHowItsSourceIs()
{
    m_modes->modes.setOnlyThisPc(false);
    show(SourcesQml);
    QVERIFY(find(QStringLiteral("2 on")));
    QVERIFY(find(QStringLiteral("Not signed in")));
    QVERIFY(find(QStringLiteral("No songs yet")));
    QVERIFY(find(QStringLiteral("Sign in")));

    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QTRY_VERIFY(find(QStringLiteral("Signed in as user")));
    QVERIFY(find(QStringLiteral("Sign out")));
    QVERIFY(find(QStringLiteral("Paused while you're signed in")));

    m_modes->modes.setOnlyThisPc(true);
    QTRY_VERIFY(!find(QStringLiteral("Signed in as user")));
    QVERIFY(find(QStringLiteral("Paused")));
    QVERIFY(find(QStringLiteral("No songs yet")));
}

void MusicSourcesTest::theCardsLeadToTheirSources()
{
    m_modes->modes.setOnlyThisPc(false);
    show(SourcesQml);
    QSignalSpy signInRequested(m_source.get(), &lmp::ui::SourceModeViewModel::signInRequested);
    click(QStringLiteral("Sign in"));
    QCOMPARE(signInRequested.count(), 1);

    // The first of the two is the addons'.
    click(QStringLiteral("Manage"));
    QCOMPARE(m_navigator->currentKind(), static_cast<int>(Route::Kind::Addons));

    // Signing out asks first.
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    click(QStringLiteral("Sign out"));
    QTRY_VERIFY(find(QStringLiteral("Your synced library will require signing in again on this device.")));
    QVERIFY(m_source->signedIn());
}

void MusicSourcesTest::theLabelTurnsOnlyThisPcOff()
{
    show(SourcesQml);
    QVERIFY(m_source->onlyThisPc());
    QVERIFY(find(QStringLiteral("This PC only")));
    click(QStringLiteral("Turn off"));
    QTRY_VERIFY(!find(QStringLiteral("This PC only")));
    QCOMPARE(m_modes->modes.mode(), SourceMode::Addons);
}

void MusicSourcesTest::theFirstStartGoesOnWithoutAnAccount()
{
    m_firstRun->decide(lmp::core::mode::SourceChoiceInputs{});
    show(FirstStartQml);
    QTRY_VERIFY(find(QStringLiteral("Sign in with Magneto")));

    // The way back out of it is on, not away.
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QVERIFY(find(QStringLiteral("Sign in with Magneto")));

    click(QStringLiteral("Continue without an account"));
    QTRY_VERIFY(!m_firstRun->shown());
    QCOMPARE(m_modes->modes.mode(), SourceMode::Addons);
    QVERIFY(!find(QStringLiteral("Sign in with Magneto")));
}

void MusicSourcesTest::playbackSetupReleasesEachDialogOnClose()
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

void MusicSourcesTest::theSignInScreenGoesOnWithoutAnAccount()
{
    show(SignInQml);
    QTRY_VERIFY(find(QStringLiteral("Sign in with Magneto")));
    click(QStringLiteral("Continue without an account"));
    QTRY_VERIFY(!find(QStringLiteral("Sign in with Magneto")));
    QVERIFY(!m_source->signedIn());
}

QTEST_MAIN(MusicSourcesTest)
#include "tst_music_sources.moc"
