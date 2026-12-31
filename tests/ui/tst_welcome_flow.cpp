#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "../core/CatalogFixtures.h"
#include "../core/FakePlaybackClock.h"
#include "../core/ModeServiceFixture.h"
#include "core/account/AccountServerChoice.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/account/MusicSyncService.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "core/db/AccountOutboxRepository.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/motion/MotionEffects.h"
#include "ui/navigation/Navigator.h"
#include "ui/settings/RegionLanguagesViewModel.h"
#include "ui/settings/SourceModeViewModel.h"
#include "ui/shell/AppRoot.h"
#include "ui/shell/ProfileViewModel.h"
#include "ui/shell/WindowChromeViewModel.h"
#include "ui/toasts/ToastQueue.h"
#include "ui/welcome/WelcomeViewModel.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

using lmp::test::FakeHttpTransport;

namespace {

constexpr char FlowQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 1100
    height: 800
    visible: true
    WelcomeFlow { anchors.fill: parent }
    Component.onCompleted: Motion.reduced = true
}
)";

constexpr char Regions[] = "{'storefronts':[{'code':'in','name':'India'},{'code':'br','name':'Brazil'}]}";
constexpr char Languages[] =
    "{'languages':[{'code':'hi','name':'Hindi','nativeName':'हिन्दी'},{'code':'en','name':'English','nativeName':'English'},"
    "{'code':'ta','name':'Tamil','nativeName':'தமிழ்'},{'code':'ar','name':'Arabic','nativeName':'العربية'},"
    "{'code':'ja','name':'Japanese','nativeName':'日本語'},{'code':'es','name':'Spanish','nativeName':'Español'}],"
    "'regions':{'in':['hi','en','ta']}}";
constexpr char Artists[] =
    "{'artists':[{'name':'Mira Sol','provider':'source-a','catalogId':'1'},"
    "{'name':'Otis Bell','provider':'source-a','catalogId':'2'},"
    "{'name':'Lena Frost','provider':'source-a','catalogId':'3'},"
    "{'name':'Danny Lux','provider':'source-a','catalogId':'4'}]}";

QQuickItem* findNamed(QQuickItem* root, const QString& type, const QString& name)
{
    if (!root->isVisible()) {
        return nullptr;
    }
    const bool isType = QString::fromLatin1(root->metaObject()->className()).startsWith(type);
    const char* key = type == QLatin1StringView("LanguageTile") ? "language" : "artist";
    const char* label = type == QLatin1StringView("LanguageTile") ? "name" : "title";
    if (isType && root->property(key).toMap().value(QLatin1StringView(label)).toString() == name) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findNamed(child, type, name)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace

// The first start's screens over a made-up account: picking keeps every tile in place, and
// the steps lead on once enough is picked.
class WelcomeFlowTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void pickingKeepsTheTiles();
    void threeArtistsLeadOn();

private:
    [[nodiscard]] QQuickItem* tile(const QString& name)
    {
        return findNamed(m_window->contentItem(), QStringLiteral("LanguageTile"), name);
    }
    [[nodiscard]] QQuickItem* artist(const QString& name)
    {
        return findNamed(m_window->contentItem(), QStringLiteral("WelcomeArtistCard"), name);
    }
    void click(const QQuickItem* item)
    {
        QVERIFY(item);
        // What just appeared takes clicks once it has been laid out and drawn.
        m_window->grabWindow();
        const QPointF centre = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centre.toPoint());
    }

    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::db::AccountOutboxRepository> m_outbox;
    FakePlaybackClock m_clock;
    std::unique_ptr<lmp::core::account::MusicSyncService> m_sync;
    std::unique_ptr<lmp::core::catalog::CatalogClient> m_catalogClient;
    std::unique_ptr<lmp::core::catalog::CatalogService> m_catalog;
    std::unique_ptr<lmp::core::account::LocalAccountSignOut> m_signOut;
    std::unique_ptr<lmp::core::account::AccountServerChoice> m_serverChoice;
    lmp::ui::MotionEffects m_effects;
    lmp::ui::WindowChromeViewModel m_chrome{nullptr};
    lmp::ui::ToastQueue m_toasts;
    lmp::ui::Navigator m_navigator;
    std::unique_ptr<lmp::ui::SourceModeViewModel> m_source;
    std::unique_ptr<lmp::ui::ProfileViewModel> m_profile;
    std::unique_ptr<lmp::ui::RegionLanguagesViewModel> m_regions;
    std::unique_ptr<lmp::ui::WelcomeViewModel> m_welcome;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

void WelcomeFlowTest::init()
{
    QTest::failOnWarning(QRegularExpression(QStringLiteral("^qrc:|TypeError|ReferenceError|Binding loop")));
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    auto& session = m_modes->session;
    m_outbox = std::make_unique<lmp::core::db::AccountOutboxRepository>(m_modes->library.database());
    m_sync = std::make_unique<lmp::core::account::MusicSyncService>(lmp::core::account::MusicSyncService::Dependencies{
        .transport = session.client,
        .session = session.service,
        .mode = m_modes->modes,
        .accounts = m_modes->accounts,
        .outbox = *m_outbox,
        .settings = session.settings,
        .gate = session.gate,
        .clock = m_clock,
        .nowUtc = [] { return QStringLiteral("2026-11-25T10:00:00Z"); }});
    m_catalogClient = std::make_unique<lmp::core::catalog::CatalogClient>(session.client);
    m_catalog = std::make_unique<lmp::core::catalog::CatalogService>(lmp::core::catalog::CatalogService::Dependencies{
        *m_catalogClient, session.service, m_modes->accounts, session.settings, m_clock, lmp::test::testTags()});
    m_signOut = std::make_unique<lmp::core::account::LocalAccountSignOut>(session.service);
    m_serverChoice = std::make_unique<lmp::core::account::AccountServerChoice>(
        lmp::core::account::AccountServerChoice::Dependencies{.client = session.client,
                                                              .session = session.service,
                                                              .mode = m_modes->modes,
                                                              .settings = session.settings});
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
                                         .navigator = m_navigator});
    m_regions = std::make_unique<lmp::ui::RegionLanguagesViewModel>(lmp::ui::RegionLanguagesViewModel::Parts{
        *m_catalog, *m_catalogClient, session.client, session.service, session.settings, m_clock, m_toasts});
    m_welcome = std::make_unique<lmp::ui::WelcomeViewModel>(
        lmp::ui::WelcomeViewModel::Parts{.client = session.client,
                                         .session = session.service,
                                         .sync = *m_sync,
                                         .accounts = m_modes->accounts,
                                         .settings = session.settings,
                                         .catalog = m_catalog.get(),
                                         .regionName = [this] { return m_regions->regionName(); }});
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.windowChrome = &m_chrome,
                                                                        .navigator = &m_navigator,
                                                                        .source = m_source.get(),
                                                                        .profile = m_profile.get(),
                                                                        .welcome = m_welcome.get(),
                                                                        .regionLanguages = m_regions.get(),
                                                                        .effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());

    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    FakeHttpTransport& network = session.transport;
    network.script(QStringLiteral("/v1/music/catalog/storefronts"), FakeHttpTransport::ok(lmp::test::json(Regions)));
    network.script(QStringLiteral("/v1/music/languages"), FakeHttpTransport::ok(lmp::test::json(Languages)));
    // Read by the flow and saved by its first step; the region list may read them too.
    for (int request = 0; request < 4; ++request) {
        network.script(QStringLiteral("/v1/music/preferences"), FakeHttpTransport::ok("{}"));
    }
    network.script(QStringLiteral("/v1/music/catalog/artists/suggested"),
                   FakeHttpTransport::ok(lmp::test::json(Artists)));
    for (int pick = 0; pick < 3; ++pick) {
        network.script(QStringLiteral("/v1/music/artist-follow"), FakeHttpTransport::ok("{}"));
    }
    m_welcome->open(true);

    m_engine = std::make_unique<QQmlEngine>();
    m_engine->addImageProvider(QString(lmp::ui::PlaceholderArtImageProvider::ProviderId),
                               std::make_unique<lmp::ui::PlaceholderArtImageProvider>().release());
    QQmlComponent component(m_engine.get());
    component.setData(FlowQml, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void WelcomeFlowTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_welcome.reset();
    m_regions.reset();
    m_profile.reset();
    m_source.reset();
    m_serverChoice.reset();
    m_signOut.reset();
    m_catalog.reset();
    m_catalogClient.reset();
    m_sync.reset();
    m_outbox.reset();
    m_modes.reset();
}

void WelcomeFlowTest::pickingKeepsTheTiles()
{
    QTRY_VERIFY(tile(QStringLiteral("Japanese")));
    const QPointer<QQuickItem> japanese = tile(QStringLiteral("Japanese"));
    const QPointer<QQuickItem> hindi = tile(QStringLiteral("Hindi"));
    QVERIFY(!japanese->property("chosen").toBool());
    QVERIFY(hindi->property("chosen").toBool());

    click(japanese);
    QTRY_VERIFY(japanese && japanese->property("chosen").toBool());
    QVERIFY(hindi);
    QCOMPARE(tile(QStringLiteral("Hindi")), hindi.data());

    // A search leaves out the others and brings them back in their places.
    m_welcome->setLanguageQuery(QStringLiteral("japan"));
    QTRY_VERIFY(!tile(QStringLiteral("Hindi")));
    QCOMPARE(tile(QStringLiteral("Japanese")), japanese.data());
    m_welcome->setLanguageQuery(QString());
    QTRY_VERIFY(tile(QStringLiteral("Hindi")));
}

void WelcomeFlowTest::threeArtistsLeadOn()
{
    QTRY_VERIFY(m_welcome->canContinue());
    m_welcome->next();
    QTRY_VERIFY(artist(QStringLiteral("Mira Sol")));
    QVERIFY(!m_welcome->canContinue());

    const QPointer<QQuickItem> first = artist(QStringLiteral("Mira Sol"));
    click(first);
    QTRY_VERIFY(first && first->property("picked").toBool());
    QCOMPARE(m_welcome->missing(), 2);
    click(artist(QStringLiteral("Otis Bell")));
    click(artist(QStringLiteral("Lena Frost")));
    QTRY_VERIFY(m_welcome->canContinue());
    QCOMPARE(artist(QStringLiteral("Mira Sol")), first.data());

    m_welcome->back();
    QTRY_VERIFY(tile(QStringLiteral("Hindi")));
    QVERIFY(!artist(QStringLiteral("Mira Sol")));
}

QTEST_MAIN(WelcomeFlowTest)
#include "tst_welcome_flow.moc"
