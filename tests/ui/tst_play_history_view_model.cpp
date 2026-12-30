#include <QObject>
#include <QStringList>
#include <QTest>

#include <memory>

#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/model/CatalogSourceKey.h"
#include "ui/menus/MenuItemListModel.h"
#include "ui/player/PlayHistoryViewModel.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::core::Track;
using lmp::ui::PlayHistoryViewModel;

// The side panel's History against a real player controller (fake audio) and a
// temporary library.
class PlayHistoryViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void readsOnlyWhileShown();
    void playsASongWithTheRestToFollow();
    void aRowThatIsNotThereDoesNothing();
    void theMenuIsTheSongs();

private:
    void recordPlay(const QString& name, quint64 order);
    [[nodiscard]] QStringList titles() const;

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_player;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_library;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::ui::TrackMenuController> m_menu;
    std::unique_ptr<PlayHistoryViewModel> m_history;
};

void PlayHistoryViewModelTest::init()
{
    m_fixture = std::make_unique<PlayerFixture>();
    QVERIFY(m_fixture->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_player = m_fixture->makeController();
    m_library = std::make_unique<lmp::core::db::LibraryQueries>(m_fixture->library.database());
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(m_fixture->library.database());
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(m_fixture->library.database());
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_player, m_fixture->tracks, *m_collections, *m_groups, m_modes->modes, *m_gate});
    m_menu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_history = std::make_unique<PlayHistoryViewModel>(PlayHistoryViewModel::Parts{
        .library = *m_library, .player = *m_player, .actions = *m_actions, .trackMenu = *m_menu});

    recordPlay(QStringLiteral("a"), 1);
    recordPlay(QStringLiteral("b"), 2);
    recordPlay(QStringLiteral("c"), 3);
}

void PlayHistoryViewModelTest::cleanup()
{
    m_history.reset();
    m_menu.reset();
    m_actions.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_library.reset();
    m_player.reset();
    m_modes.reset();
    m_fixture.reset();
}

void PlayHistoryViewModelTest::recordPlay(const QString& name, quint64 order)
{
    const Track track = m_fixture->song(name);
    const QString key = lmp::core::catalogSourceKey(track);
    QVERIFY(m_fixture->tracks.upsertLocalTrack(track, key).isOk());
    QVERIFY(m_fixture->tracks.recordPlayback(key, order).isOk());
}

QStringList PlayHistoryViewModelTest::titles() const
{
    QStringList names;
    for (const Track& track : m_history->songs()->tracks()) {
        names.append(track.title);
    }
    return names;
}

void PlayHistoryViewModelTest::readsOnlyWhileShown()
{
    m_history->refresh();
    QCOMPARE(titles(), QStringList());
    m_history->setShown(true);
    QCOMPARE(titles(), QStringList({"c", "b", "a"}));
    const QModelIndex latest = m_history->songs()->index(0);
    QCOMPARE(latest.data(lmp::ui::TrackListModel::PlayedDayRole).toString(), QStringLiteral("Today"));
    QVERIFY(!latest.data(lmp::ui::TrackListModel::PlayedTimeRole).toString().isEmpty());

    recordPlay(QStringLiteral("a"), 4);
    emit m_player->playRecorded(m_fixture->song(QStringLiteral("a")));
    QCOMPARE(titles(), QStringList({"a", "c", "b"}));

    m_history->setShown(false);
    recordPlay(QStringLiteral("b"), 5);
    emit m_player->playRecorded(m_fixture->song(QStringLiteral("b")));
    QCOMPARE(titles(), QStringList({"a", "c", "b"}));
}

void PlayHistoryViewModelTest::playsASongWithTheRestToFollow()
{
    m_history->setShown(true);
    m_history->play(1);
    settle();
    QCOMPARE(m_player->currentTrack()->title, QStringLiteral("b"));
    QCOMPARE(visibleTitles(*m_player), QStringList({"a"}));
    QVERIFY(m_history->songs()->index(1).data(lmp::ui::TrackListModel::PlayingRole).toBool());
}

void PlayHistoryViewModelTest::aRowThatIsNotThereDoesNothing()
{
    m_history->setShown(true);
    m_history->play(-1);
    m_history->play(3);
    m_history->prepareMenu(3);
    settle();
    QVERIFY(!m_player->currentTrack());
    QCOMPARE(m_menu->menu()->count(), 0);
}

void PlayHistoryViewModelTest::theMenuIsTheSongs()
{
    m_history->setShown(true);
    m_history->prepareMenu(0);
    QVERIFY(m_menu->menu()->count() > 0);
}

QTEST_GUILESS_MAIN(PlayHistoryViewModelTest)
#include "tst_play_history_view_model.moc"
