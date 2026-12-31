#include <QObject>
#include <QString>
#include <QTest>

#include <memory>

#include "../core/InlineDatabaseReadRunner.h"
#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/db/CollectionRepository.h"
#include "core/db/DatabaseReader.h"
#include "core/db/GroupQueries.h"
#include "core/library/CollectionActions.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/shell/SidebarViewModel.h"

using lmp::ui::Navigator;
using lmp::ui::Route;
using lmp::ui::SidebarNavListModel;
using lmp::ui::SidebarViewModel;

// The sidebar's rows: the main views, Library's pages below their row, which
// one is lit, and what is folded.
class SidebarViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void libraryPagesFollowWhatTheSourceHas();
    void podcastsAndRadioFollowWhatTheSourceHas();
    void theOpenPageIsLit();
    void deeperPagesLeaveTheirPlaceLit();
    void foldsAreKeptBetweenRuns();

private:
    [[nodiscard]] std::unique_ptr<SidebarViewModel> makeSidebar();
    [[nodiscard]] QStringList pages() const;

    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::DatabaseReader> m_reader;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::core::CollectionActions> m_collectionActions;
    std::unique_ptr<Navigator> m_navigator;
    std::unique_ptr<SidebarViewModel> m_sidebar;
};

void SidebarViewModelTest::init()
{
    m_player = std::make_unique<PlayerFixture>();
    QVERIFY(m_player->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_controller = m_player->makeController();
    lmp::core::db::Database& database = m_player->library.database();
    m_reader = std::make_unique<lmp::core::db::DatabaseReader>(
        std::make_unique<lmp::test::InlineDatabaseReadRunner>(database));
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_controller, m_player->tracks, *m_collections, *m_groups, m_modes->modes, *m_gate});
    m_collectionActions = std::make_unique<lmp::core::CollectionActions>(*m_collections, *m_gate);
    m_navigator = std::make_unique<Navigator>();
    m_sidebar = makeSidebar();
}

void SidebarViewModelTest::cleanup()
{
    m_sidebar.reset();
    m_navigator.reset();
    m_collectionActions.reset();
    m_actions.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_reader.reset();
    m_controller.reset();
    m_modes.reset();
    m_player.reset();
}

std::unique_ptr<SidebarViewModel> SidebarViewModelTest::makeSidebar()
{
    return std::make_unique<SidebarViewModel>(SidebarViewModel::Parts{
        *m_navigator, *m_reader, *m_collectionActions, *m_actions, &m_player->settings});
}

QStringList SidebarViewModelTest::pages() const
{
    QStringList names;
    for (int row = 0; row < m_sidebar->libraryItems()->rowCount(); ++row) {
        names.append(m_sidebar->libraryItems()->index(row).data(SidebarNavListModel::PageRole).toString());
    }
    return names;
}

void SidebarViewModelTest::libraryPagesFollowWhatTheSourceHas()
{
    QCOMPARE(pages(), QStringLiteral("recent artists albums songs downloads").split(QLatin1Char(' ')));
    m_sidebar->setShownViews({.songs = false, .offline = false});
    QCOMPARE(pages(), QStringLiteral("recent artists albums").split(QLatin1Char(' ')));
    // The sidebar without labels lists the same pages in a menu.
    QCOMPARE(m_sidebar->libraryMenu()->count(), 3);
    QCOMPARE(m_sidebar->libraryMenu()->idAt(2), QStringLiteral("albums"));
}

void SidebarViewModelTest::podcastsAndRadioFollowWhatTheSourceHas()
{
    QCOMPARE(m_sidebar->navItems()->rowCount(), 2);
    QCOMPARE(m_sidebar->broadcastItems()->rowCount(), 0);

    m_sidebar->setShownViews({.podcasts = true, .stations = true});
    QCOMPARE(m_sidebar->navItems()->rowCount(), 2);
    QCOMPARE(m_sidebar->broadcastItems()->rowCount(), 2);
}

void SidebarViewModelTest::theOpenPageIsLit()
{
    QCOMPARE(m_sidebar->activeKind(), static_cast<int>(Route::Kind::Home));
    m_sidebar->openLibraryPage(QStringLiteral("albums"));
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Library);
    QCOMPARE(m_sidebar->activePage(), QStringLiteral("albums"));
    QVERIFY(m_sidebar->activeInLibrary());

    // The page changes within the same entry of the history.
    m_navigator->setCurrentParam(QStringLiteral("tab"), QStringLiteral("artists"));
    QCOMPARE(m_sidebar->activePage(), QStringLiteral("artists"));

    m_sidebar->openLibraryPage(SidebarViewModel::DownloadsPage);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Offline);
    QCOMPARE(m_sidebar->activePage(), QString(SidebarViewModel::DownloadsPage));
    QVERIFY(m_sidebar->activeInLibrary());

    m_sidebar->openAllPlaylists();
    QCOMPARE(m_sidebar->activePage(), QStringLiteral("playlists"));
    QVERIFY(!m_sidebar->activeInLibrary());
    m_sidebar->openLiked();
    QCOMPARE(m_sidebar->activePage(), QStringLiteral("liked"));
}

void SidebarViewModelTest::deeperPagesLeaveTheirPlaceLit()
{
    m_sidebar->openLibraryPage(QStringLiteral("albums"));
    m_navigator->push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), QStringLiteral("album")},
                                                      {QStringLiteral("key"), QStringLiteral("Daylight")}}));
    QCOMPARE(m_sidebar->activePage(), QStringLiteral("albums"));
    m_sidebar->openView(static_cast<int>(Route::Kind::Browse));
    QCOMPARE(m_sidebar->activeKind(), static_cast<int>(Route::Kind::Browse));
    m_navigator->back();
    QCOMPARE(m_sidebar->activePage(), QStringLiteral("albums"));
}

void SidebarViewModelTest::foldsAreKeptBetweenRuns()
{
    QVERIFY(m_sidebar->libraryOpen());
    QVERIFY(m_sidebar->playlistsOpen());
    m_sidebar->setLibraryOpen(false);
    m_sidebar = makeSidebar();
    QVERIFY(!m_sidebar->libraryOpen());
    QVERIFY(m_sidebar->playlistsOpen());
}

QTEST_MAIN(SidebarViewModelTest)
#include "tst_sidebar_view_model.moc"
