#include <QObject>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QString>
#include <QTest>

#include <memory>

#include "ModeServiceFixture.h"
#include "PlayerFixture.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/library/MissingFiles.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/mode/SourceMode.h"
#include "core/model/CatalogSourceKey.h"
#include "core/radiometa/StationList.h"

using lmp::core::TrackActions;
using lmp::core::Track;
using lmp::core::mode::SourceMode;

// What a song's menu does: play, like and playlists, each asking the mode first.
class TrackActionsTest : public QObject {
    Q_OBJECT

private slots:
    void aRefusedShareSaysWhy();
    void theServicesEpisodeOpensOnlyItsPodcast();
    void init();
    void cleanup();
    void localSongsPlayRemoteOnesNeedStreaming();
    void playNextAndQueueReachThePlayer();
    void likeFlipsAndPersists();
    void closedGateRefusesChanges();
    void playlistsAddRemoveAndCreate();
    void accountSongsWaitForAccountSync();
    void openingPagesIsReported();
    void songsThatOnlyCanBeFoundAskForASource();
    void aListPlayedNextGoesInAtOnceAndInOrder();
    void songsWithoutASourceStayOutOfTheList();
    void melometaOpensOnlyThePagesItNames();
    void anAddonsOwnSongOpensItsPages();
    void radiometaPlaysItsStationsByItself();
    void anAddonMayPlayOnlyItsOwnSongs();
    void aSongWithoutItsFileLeavesTheMusicAlone();
    void listsSkipSongsWithoutTheirFile();

private:
    [[nodiscard]] Track remoteSong() const;
    // Actions that look for the songs' files.
    void watchFiles();
    [[nodiscard]] Track songOnDisk(const QString& title) const;

    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::MissingFiles> m_missing;
    QTemporaryDir m_folder;
    std::unique_ptr<TrackActions> m_actions;
};

void TrackActionsTest::init()
{
    m_player = std::make_unique<PlayerFixture>();
    QVERIFY(m_player->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_controller = m_player->makeController();
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(m_player->library.database());
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(m_player->library.database());
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<TrackActions>(TrackActions::Dependencies{
        *m_controller, m_player->tracks, *m_collections, *m_groups, m_modes->modes, *m_gate});
}

void TrackActionsTest::cleanup()
{
    m_actions.reset();
    m_missing.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_controller.reset();
    m_modes.reset();
    m_player.reset();
}

Track TrackActionsTest::remoteSong() const
{
    Track track;
    track.title = QStringLiteral("Remote");
    track.artist = QStringLiteral("Artist");
    track.sourceKind = QStringLiteral("remote");
    track.origin = QStringLiteral("account");
    track.remoteId = QStringLiteral("r1");
    track.sourceUrl = QStringLiteral("https://example.invalid/r1");
    return track;
}

void TrackActionsTest::watchFiles()
{
    m_missing = std::make_unique<lmp::core::MissingFiles>([]() { return QList<Track>(); });
    m_actions = std::make_unique<TrackActions>(TrackActions::Dependencies{.player = *m_controller,
                                                                          .tracks = m_player->tracks,
                                                                          .collections = *m_collections,
                                                                          .groups = *m_groups,
                                                                          .mode = m_modes->modes,
                                                                          .gate = *m_gate,
                                                                          .missingFiles = m_missing.get()});
}

Track TrackActionsTest::songOnDisk(const QString& title) const
{
    Track track;
    track.title = title;
    track.artist = QStringLiteral("Artist");
    track.sourceKind = QStringLiteral("local");
    track.filePath = m_folder.filePath(title + QStringLiteral(".mp3"));
    QFile file(track.filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "The test's song could not be written.";
    }
    return track;
}

void TrackActionsTest::aSongWithoutItsFileLeavesTheMusicAlone()
{
    watchFiles();
    const Track kept = songOnDisk(QStringLiteral("Kept"));
    const Track lost = songOnDisk(QStringLiteral("Lost"));
    QVERIFY(QFile::remove(lost.filePath));
    QSignalSpy missing(m_actions.get(), &TrackActions::fileMissing);

    QVERIFY(m_actions->play(kept));
    QVERIFY(!m_actions->play(lost, {kept, lost}));
    QVERIFY(!m_actions->playNext(lost));
    QVERIFY(!m_actions->addToQueue(lost));

    QCOMPARE(missing.count(), 3);
    QCOMPARE(m_controller->currentTrack()->title, QStringLiteral("Kept"));
}

void TrackActionsTest::listsSkipSongsWithoutTheirFile()
{
    watchFiles();
    const Track lost = songOnDisk(QStringLiteral("Lost"));
    const Track kept = songOnDisk(QStringLiteral("Kept"));
    QVERIFY(QFile::remove(lost.filePath));
    QSignalSpy missing(m_actions.get(), &TrackActions::fileMissing);

    QVERIFY(m_actions->playList({lost, kept}));
    QCOMPARE(m_controller->currentTrack()->title, QStringLiteral("Kept"));
    QCOMPARE(m_controller->queue().visibleQueue().size(), 0);
    QCOMPARE(missing.count(), 0);

    // Nothing left to play says why.
    QVERIFY(!m_actions->playList({lost}));
    QCOMPARE(missing.count(), 1);
}

void TrackActionsTest::localSongsPlayRemoteOnesNeedStreaming()
{
    const Track local = m_player->song(QStringLiteral("One"));
    QVERIFY(m_actions->canPlay(local));
    QVERIFY(!m_actions->canPlay(remoteSong()));
    Track gone = local;
    gone.unavailable = true;
    QVERIFY(!m_actions->canPlay(gone));

    QVERIFY(m_actions->play(local, m_player->songs({QStringLiteral("One"), QStringLiteral("Two")})));
    settle();
    QCOMPARE(lastOpenedTitle(m_player->audio), QStringLiteral("One"));
    QVERIFY(!m_actions->play(remoteSong()));
}

void TrackActionsTest::playNextAndQueueReachThePlayer()
{
    QVERIFY(m_actions->play(m_player->song(QStringLiteral("One"))));
    settle();
    QVERIFY(m_actions->addToQueue(m_player->song(QStringLiteral("Last"))));
    QVERIFY(m_actions->playNext(m_player->song(QStringLiteral("Next"))));
    const QStringList titles = visibleTitles(*m_controller);
    QVERIFY(titles.contains(QStringLiteral("Next")));
    QVERIFY(titles.contains(QStringLiteral("Last")));
    QVERIFY(titles.indexOf(QStringLiteral("Next")) < titles.indexOf(QStringLiteral("Last")));
}

void TrackActionsTest::likeFlipsAndPersists()
{
    const Track song = m_player->song(QStringLiteral("One"));
    const QString key = lmp::core::catalogSourceKey(song);
    QSignalSpy liked(m_actions.get(), &TrackActions::likedChanged);
    QCOMPARE(m_actions->toggleLike(song), std::optional<bool>(true));
    QVERIFY(m_player->tracks.isLiked(key));
    QCOMPARE(liked.count(), 1);
    QCOMPARE(liked.first().at(0).toString(), key);
    QCOMPARE(m_actions->toggleLike(song), std::optional<bool>(false));
    QVERIFY(!m_player->tracks.isLiked(key));
}

void TrackActionsTest::closedGateRefusesChanges()
{
    QVERIFY(m_gate->closeAdmissions());
    QCOMPARE(m_actions->toggleLike(m_player->song(QStringLiteral("One"))), std::nullopt);
    QVERIFY(!m_actions->addToNewPlaylist(m_player->song(QStringLiteral("One")), QStringLiteral("Mix")));
}

void TrackActionsTest::playlistsAddRemoveAndCreate()
{
    QSignalSpy lists(m_actions.get(), &TrackActions::playlistsChanged);
    QSignalSpy changed(m_actions.get(), &TrackActions::playlistChanged);
    const lmp::core::Result<QString> key = m_actions->addToNewPlaylist(m_player->song(QStringLiteral("One")),
                                                                       QStringLiteral("  Road Trip "));
    QVERIFY(key);
    QCOMPARE(lists.count(), 1);
    QCOMPARE(m_actions->playlists().size(), 1);
    QCOMPARE(m_actions->playlists().first().title, QStringLiteral("Road Trip"));
    QCOMPARE(m_actions->playlists().first().trackCount, 1);

    QVERIFY(m_actions->addToPlaylist(m_player->song(QStringLiteral("Two")), key.value()));
    QCOMPARE(m_actions->playlists().first().trackCount, 2);
    QVERIFY(changed.count() >= 2);

    // Removing needs the song's row, as a playlist page has it.
    Track second = m_player->song(QStringLiteral("Two"));
    second.rowId = m_player->library.number("SELECT Id FROM Tracks WHERE Title='Two';");
    QVERIFY(second.rowId > 0);
    QVERIFY(m_actions->removeFromPlaylist(second, key.value()));
    QCOMPARE(m_actions->playlists().first().trackCount, 1);

    QVERIFY(!m_actions->addToNewPlaylist(m_player->song(QStringLiteral("One")), QStringLiteral("   ")));
}

void TrackActionsTest::accountSongsWaitForAccountSync()
{
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(SourceMode::Account));
    QVERIFY(!m_actions->canKeep(remoteSong()));
    QCOMPARE(m_actions->toggleLike(remoteSong()), std::nullopt);
    // Local songs keep their likes in every mode.
    QVERIFY(m_actions->canKeep(m_player->song(QStringLiteral("One"))));
}

void TrackActionsTest::openingPagesIsReported()
{
    QSignalSpy album(m_actions.get(), &TrackActions::albumRequested);
    QSignalSpy artist(m_actions.get(), &TrackActions::artistRequested);
    m_actions->openAlbum(m_player->song(QStringLiteral("One")));
    m_actions->openArtist(m_player->song(QStringLiteral("One")));
    QCOMPARE(album.count(), 1);
    QCOMPARE(artist.count(), 1);
}

void TrackActionsTest::songsThatOnlyCanBeFoundAskForASource()
{
    QSignalSpy needed(m_actions.get(), &TrackActions::playbackSourceNeeded);
    // Only this PC's music never offered these songs, so it stays quiet.
    m_modes->modes.setOnlyThisPc(true);
    QVERIFY(!m_actions->play(remoteSong()));
    QCOMPARE(needed.count(), 0);

    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    QVERIFY(m_actions->needsPlaybackSource(remoteSong()));
    QVERIFY(!m_actions->play(remoteSong()));
    QVERIFY(!m_actions->playNext(remoteSong()));
    QVERIFY(!m_actions->addToQueue(remoteSong()));
    QVERIFY(!m_actions->playList({remoteSong()}));
    QVERIFY(!m_actions->playAllNext({remoteSong(), remoteSong()}));
    QVERIFY(!m_actions->shufflePlay({remoteSong()}));
    QVERIFY(!m_actions->addAllToQueue({remoteSong()}));
    QCOMPARE(needed.count(), 7);

    // A list with a song of this PC plays that song and asks nothing.
    const Track local = m_player->song(QStringLiteral("One"));
    QVERIFY(!m_actions->needsPlaybackSource(local));
    QVERIFY(m_actions->playList({remoteSong(), local}));
    settle();
    QCOMPARE(lastOpenedTitle(m_player->audio), QStringLiteral("One"));
    QVERIFY(m_actions->playAllNext({remoteSong(), local}));
    QCOMPARE(needed.count(), 7);
}

void TrackActionsTest::aListPlayedNextGoesInAtOnceAndInOrder()
{
    const Track one = m_player->song(QStringLiteral("One"));
    QVERIFY(m_actions->play(one, {one, m_player->song(QStringLiteral("Last"))}));
    const QSignalSpy changes(m_controller.get(), &lmp::core::PlayerController::queueChanged);

    QVERIFY(m_actions->playAllNext(m_player->songs({"Two", "Three", "Four"})));

    QCOMPARE(changes.count(), 1);
    QCOMPARE(visibleTitles(*m_controller), QStringList({"Two", "Three", "Four", "Last"}));
}

void TrackActionsTest::songsWithoutASourceStayOutOfTheList()
{
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    const Track one = m_player->song(QStringLiteral("One"));
    const Track two = m_player->song(QStringLiteral("Two"));
    QVERIFY(m_actions->play(one, {one, remoteSong(), two}));
    QCOMPARE(visibleTitles(*m_controller), QStringList{QStringLiteral("Two")});

    m_modes->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    QVERIFY(m_actions->play(one, {one, remoteSong(), two}));
    QCOMPARE(m_controller->visibleQueue().size(), 2);
}

void TrackActionsTest::radiometaPlaysItsStationsByItself()
{
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_modes->modes.setConnectivity({.online = true, .metered = false});
    Track station = remoteSong();
    station.origin = lmp::core::addon::AddonOrigin;
    station.sourceUrl = lmp::core::addon::addonSongSourceUrl(
        {.addonId = lmp::core::radiometa::RadiometaId,
         .songId = QStringLiteral("960cf833-0601-11e8-ae97-52543be04c81"),
         .kind = lmp::core::addon::AddonSongKind::Station});
    QVERIFY(m_actions->canPlay(station));
    QVERIFY(!m_actions->canPlay(remoteSong()));

    // No playback source would help it, not even one that is there.
    m_modes->modes.setRadiometaEnabled(false);
    QVERIFY(!m_actions->canPlay(station));
    QVERIFY(!m_actions->needsPlaybackSource(station));
    m_modes->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    QVERIFY(m_actions->canPlay(remoteSong()));
    QVERIFY(!m_actions->canPlay(station));

    // Also beside an account's server.
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    m_modes->modes.setAccountServerFeatures(QStringList{QStringLiteral("catalog")});
    QVERIFY(m_modes->modes.setMode(SourceMode::Account));
    QVERIFY(!m_actions->canPlay(station));
    m_modes->modes.setRadiometaEnabled(true);
    QVERIFY(m_actions->canPlay(station));
}

void TrackActionsTest::anAddonMayPlayOnlyItsOwnSongs()
{
    using lmp::core::addon::AddonAbility;
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_modes->modes.setConnectivity({.online = true, .metered = false});
    Track own = remoteSong();
    own.origin = lmp::core::addon::AddonOrigin;
    own.sourceUrl = lmp::core::addon::addonSongSourceUrl({QStringLiteral("archive"), QStringLiteral("a")});

    m_modes->modes.setAddonAbilities(AddonAbility::Search | AddonAbility::Stream);
    QVERIFY(m_actions->canPlay(own));
    QVERIFY(!m_actions->canPlay(remoteSong()));
    QVERIFY(m_actions->needsPlaybackSource(remoteSong()));

    m_modes->modes.setAddonAbilities(AddonAbility::Search);
    QVERIFY(!m_actions->canPlay(own));
    QVERIFY(m_actions->needsPlaybackSource(own));
}

void TrackActionsTest::melometaOpensOnlyThePagesItNames()
{
    using Source = TrackActions::PageSource;
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    Track found = remoteSong();
    found.origin = QStringLiteral("melometa");
    found.sourceTag = QStringLiteral("melometa");
    found.album = QStringLiteral("Daylight");
    QCOMPARE(m_actions->artistPageSource(found), Source::Library);
    QCOMPARE(m_actions->albumPageSource(found), Source::Library);
    // Neither Melometa nor the library has a page for it.
    QVERIFY(!m_actions->canOpenArtist(found));
    QVERIFY(!m_actions->canOpenAlbum(found));

    found.artistCatalogId = QStringLiteral("00000000-0000-4000-8000-000000000001");
    found.albumCatalogId = QStringLiteral("00000000-0000-4000-8000-000000000002");
    QCOMPARE(m_actions->artistPageSource(found), Source::Provider);
    QCOMPARE(m_actions->albumPageSource(found), Source::Provider);
    QVERIFY(m_actions->canOpenArtist(found));
    QVERIFY(m_actions->canOpenAlbum(found));

    // Another service's ids mean nothing here, but the library has the song.
    found.sourceTag = QStringLiteral("other");
    found.rowId = 7;
    QCOMPARE(m_actions->artistPageSource(found), Source::Library);
    QVERIFY(m_actions->canOpenArtist(found));
    QVERIFY(m_actions->canOpenAlbum(m_player->song(QStringLiteral("One"))));
}

void TrackActionsTest::anAddonsOwnSongOpensItsPages()
{
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    using Source = TrackActions::PageSource;
    using lmp::core::addon::AddonAbility;
    Track offered = remoteSong();
    offered.origin = lmp::core::addon::AddonOrigin;
    offered.sourceUrl = lmp::core::addon::addonSongSourceUrl({QStringLiteral("addon-1"), QStringLiteral("a")});
    offered.album = QStringLiteral("Daylight");
    QVERIFY(!m_actions->canOpenArtist(offered));
    QVERIFY(!m_actions->canOpenAlbum(offered));

    offered.rowId = 7;
    QVERIFY(m_actions->canOpenArtist(offered));
    QVERIFY(m_actions->canOpenAlbum(offered));

    // An addon with pages opens the artist by name, the album only by its id.
    m_modes->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | AddonAbility::Search | AddonAbility::Pages);
    QCOMPARE(m_actions->artistPageSource(offered), Source::Provider);
    QCOMPARE(m_actions->albumPageSource(offered), Source::Library);
    offered.albumCatalogId = QStringLiteral("b");
    QCOMPARE(m_actions->albumPageSource(offered), Source::Provider);

    // The library shows such songs only while addons are in use.
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    QVERIFY(!m_actions->canOpenArtist(offered));
    QVERIFY(!m_actions->canOpenAlbum(offered));
}

void TrackActionsTest::aRefusedShareSaysWhy()
{
    QSignalSpy refused(m_actions.get(), &TrackActions::shareRefused);
    QSignalSpy requested(m_actions.get(), &TrackActions::shareRequested);
    m_actions->share(m_player->song(QStringLiteral("One")));
    QCOMPARE(requested.count(), 0);
    QCOMPARE(refused.count(), 1);
    QVERIFY(!refused.first().at(0).toString().isEmpty());
}

void TrackActionsTest::theServicesEpisodeOpensOnlyItsPodcast()
{
    using Source = TrackActions::PageSource;
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(SourceMode::Account));
    m_modes->modes.setConnectivity({.online = true, .metered = false});
    Track episode = lmp::core::catalog::trackOfServiceId(QStringLiteral("episode:7-1a")).value_or(Track{});
    episode.title = QStringLiteral("Episode");
    QVERIFY(m_actions->canPlay(episode));
    QVERIFY(!m_actions->canShare(episode));
    QVERIFY(!m_actions->canOpenArtist(episode));
    QCOMPARE(m_actions->albumPageSource(episode), Source::Provider);

    const Track station =
        lmp::core::catalog::trackOfServiceId(QStringLiteral("station:11111111-2222-4333-8444-555555555551"))
            .value_or(Track{});
    QVERIFY(m_actions->canPlay(station));
    QVERIFY(!m_actions->canOpenArtist(station));
    QVERIFY(!m_actions->canOpenAlbum(station));
}

QTEST_MAIN(TrackActionsTest)
#include "tst_track_actions.moc"
