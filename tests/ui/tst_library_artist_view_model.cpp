#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include <memory>

#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/db/CollectionRepository.h"
#include "core/db/FollowedArtistRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"
#include "core/library/ArtistFollowService.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/model/CatalogSourceKey.h"
#include "ui/library/ArtistAlbumModel.h"
#include "ui/library/LibraryArtistViewModel.h"
#include "ui/toasts/ToastQueue.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::core::Track;
using lmp::ui::ArtistAlbumModel;
using lmp::ui::LibraryArtistViewModel;

// The artist on Library's Artists page: the songs album by album, played as
// one list in that order, and following.
class LibraryArtistViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void songsStandUnderTheirAlbums();
    void playingGoesOnThroughEveryAlbum();
    void aReloadKeepsTheAlbumsInPlace();
    void artistsCanBeFollowed();
    void noArtistShowsNothing();

private:
    void addSong(const QString& title, const QString& album, const QString& genre = {});
    [[nodiscard]] QString albumText(int row, int role) const;

    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_queries;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::db::FollowedArtistRepository> m_followed;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::core::ArtistFollowService> m_follows;
    std::unique_ptr<lmp::ui::TrackMenuController> m_menu;
    std::unique_ptr<lmp::ui::ToastQueue> m_toasts;
    std::unique_ptr<LibraryArtistViewModel> m_artist;
};

void LibraryArtistViewModelTest::init()
{
    m_player = std::make_unique<PlayerFixture>();
    QVERIFY(m_player->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_controller = m_player->makeController();
    lmp::core::db::Database& database = m_player->library.database();
    m_queries = std::make_unique<lmp::core::db::LibraryQueries>(database);
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_followed = std::make_unique<lmp::core::db::FollowedArtistRepository>(database);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_controller, m_player->tracks, *m_collections, *m_groups, m_modes->modes, *m_gate});
    m_follows = std::make_unique<lmp::core::ArtistFollowService>(lmp::core::ArtistFollowService::Dependencies{
        m_modes->session.client, m_modes->session.service, m_modes->modes, *m_followed, *m_gate});
    m_menu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_toasts = std::make_unique<lmp::ui::ToastQueue>();
    m_artist = std::make_unique<LibraryArtistViewModel>(
        LibraryArtistViewModel::Parts{*m_queries, *m_actions, *m_controller, *m_follows, *m_menu, *m_toasts});
}

void LibraryArtistViewModelTest::cleanup()
{
    m_artist.reset();
    m_toasts.reset();
    m_menu.reset();
    m_follows.reset();
    m_actions.reset();
    m_gate.reset();
    m_followed.reset();
    m_groups.reset();
    m_collections.reset();
    m_queries.reset();
    m_controller.reset();
    m_modes.reset();
    m_player.reset();
}

void LibraryArtistViewModelTest::addSong(const QString& title, const QString& album, const QString& genre)
{
    Track track = m_player->song(title);
    track.artist = QStringLiteral("Mira Sol");
    track.album = album;
    track.genre = genre;
    QVERIFY(m_player->tracks.upsertLocalTrack(track, lmp::core::catalogSourceKey(track)).isOk());
}

QString LibraryArtistViewModelTest::albumText(int row, int role) const
{
    return m_artist->albums()->index(row).data(role).toString();
}

void LibraryArtistViewModelTest::songsStandUnderTheirAlbums()
{
    addSong(QStringLiteral("One"), QStringLiteral("Daylight"), QStringLiteral("Pop"));
    addSong(QStringLiteral("Loose"), QString());
    addSong(QStringLiteral("Two"), QStringLiteral("daylight"));
    addSong(QStringLiteral("Three"), QStringLiteral("Evening"));
    m_artist->choose(QStringLiteral("Mira Sol"));

    QCOMPARE(m_artist->name(), QStringLiteral("Mira Sol"));
    QCOMPARE(m_artist->songCount(), 4);
    QCOMPARE(m_artist->albums()->count(), 3);
    // The songs without an album come last, under a heading of their own.
    QCOMPARE(albumText(2, ArtistAlbumModel::AlbumKeyRole), QString());
    QCOMPARE(albumText(2, ArtistAlbumModel::TitleRole), QStringLiteral("Other songs"));
    int daylight = albumText(0, ArtistAlbumModel::TitleRole).toLower() == QLatin1StringView("daylight") ? 0 : 1;
    QCOMPARE(m_artist->albums()->songsAt(daylight)->count(), 2);
    QVERIFY(albumText(daylight, ArtistAlbumModel::InfoRole).startsWith(QStringLiteral("Pop · ")));
}

void LibraryArtistViewModelTest::playingGoesOnThroughEveryAlbum()
{
    addSong(QStringLiteral("One"), QStringLiteral("Daylight"));
    addSong(QStringLiteral("Two"), QStringLiteral("Evening"));
    m_artist->choose(QStringLiteral("Mira Sol"));
    const QString second = m_artist->albums()->songsAt(1)->trackAt(0).title;

    m_artist->playSong(0, 0);
    settle();
    m_controller->next();
    settle();
    QCOMPARE(lastOpenedTitle(m_player->audio), second);
    QVERIFY(m_artist->albums()->songsAt(1)->index(0).data(lmp::ui::TrackListModel::PlayingRole).toBool());

    m_artist->likeSong(1, 0);
    QVERIFY(m_artist->albums()->songsAt(1)->trackAt(0).liked);
    // Rows that are not there do nothing.
    m_artist->playSong(7, 0);
    m_artist->likeSong(0, 7);
}

void LibraryArtistViewModelTest::aReloadKeepsTheAlbumsInPlace()
{
    addSong(QStringLiteral("One"), QStringLiteral("Daylight"));
    m_artist->choose(QStringLiteral("Mira Sol"));
    QSignalSpy reset(m_artist->albums(), &QAbstractItemModel::modelReset);
    addSong(QStringLiteral("Two"), QStringLiteral("Daylight"));
    m_artist->reload();
    QCOMPARE(reset.count(), 0);
    QCOMPARE(m_artist->songCount(), 2);
    QCOMPARE(m_artist->albums()->songsAt(0)->count(), 2);

    addSong(QStringLiteral("Three"), QStringLiteral("Evening"));
    m_artist->reload();
    QCOMPARE(reset.count(), 1);
    QCOMPARE(m_artist->albums()->count(), 2);
}

void LibraryArtistViewModelTest::artistsCanBeFollowed()
{
    m_artist->choose(QStringLiteral("Mira Sol"));
    QVERIFY(m_artist->canFollow());
    QVERIFY(!m_artist->followed());
    m_artist->toggleFollow();
    QTRY_VERIFY(!m_artist->followBusy());
    QVERIFY(m_artist->followed());
    m_artist->toggleFollow();
    QTRY_VERIFY(!m_artist->followBusy());
    QVERIFY(!m_artist->followed());
}

void LibraryArtistViewModelTest::noArtistShowsNothing()
{
    addSong(QStringLiteral("One"), QStringLiteral("Daylight"));
    m_artist->choose(QStringLiteral("Mira Sol"));
    m_artist->choose(QString());
    QCOMPARE(m_artist->songCount(), 0);
    QVERIFY(m_artist->info().isEmpty());
    QVERIFY(!m_artist->canFollow());
}

QTEST_MAIN(LibraryArtistViewModelTest)
#include "tst_library_artist_view_model.moc"
