#include <QCoreApplication>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTest>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "../core/CatalogFixtures.h"
#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/catalog/CatalogItemMenu.h"
#include "ui/motion/MotionEffects.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/shell/AppRoot.h"
#include "ui/toasts/ToastQueue.h"
#include "ui/tracks/TrackMenuController.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

using lmp::core::Track;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::ChartDescriptor;
using lmp::core::catalog::ChartKind;
using lmp::core::catalog::ResourceType;
using lmp::test::FakeHttpTransport;

namespace {

const QString kChartsPath = QStringLiteral("/v1/music/catalog/charts");

// A shelf as Home has it, with the menus of its page.
constexpr auto kShelfWindow = R"(
import QtQuick
import LastMusicPlayer

Window {
    id: window

    property CatalogCardModel cards
    property int clicks: 0

    width: 700
    height: 700
    visible: true

    CatalogShelf {
        id: shelf

        width: 700
        title: "New releases"
        cards: window.cards
        onCardClicked: window.clicks += 1
        onCardMenuRequested: (index, card, at, fromKeyboard) =>
            menus.openCard(window.cards, index, card, at, fromKeyboard)
    }

    CardMenus {
        id: menus
    }
}
)";

[[nodiscard]] CatalogItem songCard(const QString& title)
{
    Track song;
    song.title = title;
    song.artist = QStringLiteral("Mara Quill");
    song.sourceKind = QStringLiteral("remote");
    song.sourceTag = QStringLiteral("tag-a");
    song.sourceUrl = QStringLiteral("https://songs.example.test/") + title;
    return {.catalogId = title, .type = ResourceType::Song, .title = title, .track = song};
}

[[nodiscard]] QStringList idsOf(const lmp::ui::MenuItemListModel& menu)
{
    QStringList ids;
    for (const lmp::ui::MenuItemListModel::Item& item : menu.items()) {
        ids.append(item.id);
    }
    return ids;
}

} // namespace

// The menus of catalogue cards: which one a card has, and that a right click only opens it.
class CardMenusTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void aRightClickOpensTheMenuAndPlaysNothing();
    void thePlayingSongIsNotOfferedAgain();
    void aChartPlaysItsSongs();
    void aCardThatOnlyLeadsToAPageOpensIt();

private:
    PlayerFixture m_player;
    lmp::test::ModeServiceFixture m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    lmp::core::UserDataOperationGate m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::core::catalog::CatalogClient> m_client;
    std::unique_ptr<lmp::core::catalog::CatalogService> m_catalog;
    lmp::ui::Navigator m_navigator;
    lmp::ui::ToastQueue m_toasts;
    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<lmp::ui::TrackMenuController> m_trackMenu;
    std::unique_ptr<lmp::ui::CatalogItemMenu> m_itemMenu;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
};

void CardMenusTest::initTestCase()
{
    QVERIFY(m_player.ok());
    m_modes.modes.start();
    QVERIFY(m_modes.validate(QStringLiteral("owner-a")));
    m_controller = m_player.makeController();
    lmp::core::db::Database& database = m_player.library.database();
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_controller, m_player.tracks, *m_collections, *m_groups, m_modes.modes, m_gate});
    m_client = std::make_unique<lmp::core::catalog::CatalogClient>(m_modes.session.client);
    m_catalog = std::make_unique<lmp::core::catalog::CatalogService>(lmp::core::catalog::CatalogService::Dependencies{
        *m_client, m_modes.session.service, m_modes.accounts, m_modes.session.settings, m_player.clock,
        lmp::test::testTags()});
    m_trackMenu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_itemMenu = std::make_unique<lmp::ui::CatalogItemMenu>(lmp::ui::CatalogItemMenu::Parts{
        .catalog = *m_catalog, .actions = *m_actions, .navigator = m_navigator, .toasts = m_toasts});
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{
        .navigator = &m_navigator,
        .trackMenu = m_trackMenu.get(),
        .catalogItemMenu = m_itemMenu.get(),
        .effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
}

void CardMenusTest::init()
{
    m_trackMenu->menu()->setItems({});
    m_itemMenu->menu()->setItems({});
}

void CardMenusTest::aRightClickOpensTheMenuAndPlaysNothing()
{
    lmp::ui::CatalogCardModel cards;
    cards.setItems({songCard(QStringLiteral("Harbour")),
                    {.catalogId = QStringLiteral("a1"), .type = ResourceType::Album, .title = QStringLiteral("Tides")}});
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(kShelfWindow, QUrl(QStringLiteral("qrc:/test/ShelfWindow.qml")));
    const std::unique_ptr<QObject> root(component.create());
    QVERIFY2(root, qPrintable(component.errorString()));
    root->setProperty("cards", QVariant::fromValue(&cards));
    auto* window = qobject_cast<QQuickWindow*>(root.get());
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QTest::qWait(300);

    // The song's card has the song menu.
    QTest::mouseClick(window, Qt::RightButton, {}, QPoint(80, 120));
    QTRY_VERIFY(idsOf(*m_trackMenu->menu()).contains(QStringLiteral("play")));
    QVERIFY(m_itemMenu->menu()->items().isEmpty());
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(300);

    // The album's has the card menu.
    QTest::mouseClick(window, Qt::RightButton, {}, QPoint(260, 120));
    QTRY_VERIFY(idsOf(*m_itemMenu->menu()).contains(QStringLiteral("details")));

    QCOMPARE(root->property("clicks").toInt(), 0);
    QVERIFY(!m_controller->currentTrack());
}

void CardMenusTest::thePlayingSongIsNotOfferedAgain()
{
    m_trackMenu->preparePlaying(m_player.song(QStringLiteral("Harbour")));

    const QStringList ids = idsOf(*m_trackMenu->menu());
    QVERIFY(!ids.contains(QStringLiteral("play")));
    QVERIFY(!ids.contains(QStringLiteral("queue")));
    QVERIFY(ids.contains(QStringLiteral("like")));
}

void CardMenusTest::aChartPlaysItsSongs()
{
    m_modes.session.transport.script(
        kChartsPath,
        FakeHttpTransport::ok(lmp::test::json(
            "{'descriptor':{'kind':'city','id':'pune','name':'Pune','title':'Top songs in Pune','resourceType':'song'},"
            "'items':[{'title':'Harbour','artist':'Mara Quill','provider':'tag-a',"
            "'sourceUrl':'https://songs.example.test/harbour','resourceType':'song','catalogId':'1'}]}")));
    const ChartDescriptor chart{.ref = {QStringLiteral("in"), ChartKind::City, QStringLiteral("pune"), ResourceType::Song},
                                .name = QStringLiteral("Pune")};

    m_itemMenu->prepareChart(chart);
    QCOMPARE(idsOf(*m_itemMenu->menu()),
             QStringList({QStringLiteral("play"), QStringLiteral("next"), QStringLiteral("queue"),
                          QStringLiteral("shuffle"), QStringLiteral("details")}));
    m_itemMenu->trigger(QStringLiteral("play"));

    QTRY_VERIFY(m_controller->currentTrack());
    QCOMPARE(m_controller->currentTrack()->title, QStringLiteral("Harbour"));

    m_itemMenu->trigger(QStringLiteral("details"));
    QCOMPARE(m_navigator.current().kind(), lmp::ui::Route::Kind::Chart);
}

void CardMenusTest::aCardThatOnlyLeadsToAPageOpensIt()
{
    bool isOpen = false;
    m_itemMenu->prepareLink([&isOpen]() { isOpen = true; });

    QCOMPARE(idsOf(*m_itemMenu->menu()), QStringList(QStringLiteral("details")));
    m_itemMenu->trigger(QStringLiteral("details"));
    QVERIFY(isOpen);
}

QTEST_MAIN(CardMenusTest)
#include "tst_card_menus.moc"
