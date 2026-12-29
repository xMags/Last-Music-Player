#include <QObject>
#include <QPromise>
#include <QSet>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <utility>
#include <vector>

#include "../core/CatalogFixtures.h"
#include "../core/DailyListsFixture.h"
#include "../core/FakePlaybackClock.h"
#include "../core/FakeTagReader.h"
#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/account/MusicSyncService.h"
#include "core/addon/AddonHomeRows.h"
#include "core/addon/AddonPages.h"
#include "core/addon/AddonRadio.h"
#include "core/addon/PersonalRows.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "core/db/AccountOutboxRepository.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"
#include "core/home/ServedWorld.h"
#include "core/library/ArtworkCache.h"
#include "core/library/CollectionActions.h"
#include "core/library/HomeMixService.h"
#include "core/library/LibraryScanner.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/melometa/DailyLists.h"
#include "core/melometa/HomeCountry.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/SimilarSongs.h"
#include "core/melometa/SongListStore.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/home/WorldHome.h"
#include "ui/home/WorldPagesViewModel.h"
#include "core/model/CatalogSourceKey.h"
#include "ui/home/HomeCatalogFeed.h"
#include "ui/home/HomeViewModel.h"
#include "ui/library/CollectionViewModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::core::Track;
using lmp::ui::HomeViewModel;
using lmp::ui::Navigator;
using lmp::ui::Route;

// Home in its offline form: greeting, hero, shortcuts, sections and their
// actions, and today's mixes (made again only when the day changes).
class HomeViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void greetingFollowsTheHour();
    void catalogRetriesBackOffToFiveMinutes();
    void emptyLibraryHasNoSections();
    void sectionsFollowTheLibrary();
    void heroIsTheLastPlay();
    void heroFollowsANewPlay();
    void shortcutsAreWholeRows();
    void playlistPopupOffersTheNewestEight();
    void mixesAreRemadeOnlyOnANewDay();
    void accountMixesAreDerivedOncePerChange();
    void cardsPlayAndOpen();
    void aSingleOnHomePlaysItsSong();
    void melometaShowsTheWorldsMusic();
    void everyCountryHasAPage();
    void playbackAddonsBringTheirRows();
    void aCountrysPageWaitsForItsLists();
    void musicChosenForTheListenerComesFirst();
    void whatIsToComeHasItsPlace();
    void nothingIsToComeForGood();
    void whatComesLateFollowsWhatIsThere();
    void lateMixesFollowTheOnesOnThePage();
    void aServersHomeKeepsTheAppsDesign();
    void aServerWithoutCategoriesKeepsItsHome();
    void anAccountsHomeHasTheExploreTiles();
    void homeEndsWithTheLibrary();

private:
    void addSong(const QString& title, const QString& artist, const QString& genre);
    void play(const QString& title, quint64 order);
    [[nodiscard]] QStringList sectionKeys() const;
    [[nodiscard]] Track stored(const QString& title);

    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_queries;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::core::CollectionActions> m_collectionActions;
    std::unique_ptr<lmp::test::FakeTagReader> m_tags;
    std::unique_ptr<QTemporaryDir> m_thumbs;
    std::unique_ptr<lmp::core::ArtworkCache> m_artwork;
    std::unique_ptr<lmp::core::LibraryScanner> m_scanner;
    std::unique_ptr<lmp::core::HomeMixService> m_mixes;
    std::unique_ptr<lmp::ui::TrackMenuController> m_menu;
    std::unique_ptr<Navigator> m_navigator;
    std::unique_ptr<lmp::ui::CollectionViewModel> m_collection;
    std::unique_ptr<HomeViewModel> m_home;
    QDate m_today{2026, 11, 23};
    double m_added = 0;
    QDateTime m_now{QDate(2026, 11, 23), QTime(9, 0)};
};

void HomeViewModelTest::init()
{
    m_added = 0;
    m_today = QDate(2026, 11, 23);
    m_now = QDateTime(QDate(2026, 11, 23), QTime(9, 0));
    m_player = std::make_unique<PlayerFixture>();
    QVERIFY(m_player->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_controller = m_player->makeController();
    lmp::core::db::Database& database = m_player->library.database();
    m_queries = std::make_unique<lmp::core::db::LibraryQueries>(database);
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_controller, m_player->tracks, *m_collections, *m_groups, m_modes->modes, *m_gate});
    m_collectionActions = std::make_unique<lmp::core::CollectionActions>(*m_collections, *m_gate);
    m_tags = std::make_unique<lmp::test::FakeTagReader>();
    m_thumbs = std::make_unique<QTemporaryDir>();
    m_artwork = std::make_unique<lmp::core::ArtworkCache>(m_thumbs->path(), nullptr);
    m_scanner = std::make_unique<lmp::core::LibraryScanner>(lmp::core::LibraryScanner::Dependencies{
        *m_tags, *m_artwork, m_player->tracks, *m_queries, m_player->settings, *m_gate});
    m_mixes = std::make_unique<lmp::core::HomeMixService>(*m_queries, *m_groups, [this] { return m_today; });
    m_menu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_navigator = std::make_unique<Navigator>();
    m_collection = std::make_unique<lmp::ui::CollectionViewModel>(lmp::ui::CollectionViewModel::Parts{
        *m_queries, *m_actions, *m_collectionActions, *m_mixes, *m_controller, m_player->settings, *m_menu, *m_navigator});
    m_home = std::make_unique<HomeViewModel>(HomeViewModel::Parts{.library = *m_queries,
                                                                  .actions = *m_actions,
                                                                  .collections = *m_collectionActions,
                                                                  .player = *m_controller,
                                                                  .scanner = *m_scanner,
                                                                  .mixes = *m_mixes,
                                                                  .trackMenu = *m_menu,
                                                                  .navigator = *m_navigator,
                                                                  .now = [this] { return m_now; }});
}

void HomeViewModelTest::cleanup()
{
    m_home.reset();
    m_collection.reset();
    m_navigator.reset();
    m_menu.reset();
    m_mixes.reset();
    m_scanner.reset();
    m_artwork.reset();
    m_thumbs.reset();
    m_tags.reset();
    m_collectionActions.reset();
    m_actions.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_queries.reset();
    m_controller.reset();
    m_modes.reset();
    m_player.reset();
}

void HomeViewModelTest::addSong(const QString& title, const QString& artist, const QString& genre)
{
    Track track = m_player->song(title);
    track.artist = artist;
    track.genre = genre;
    // Recently Added lists only songs with an added time.
    track.dateAddedSortKey = ++m_added;
    QVERIFY(m_player->tracks.upsertLocalTrack(track, lmp::core::catalogSourceKey(track)).isOk());
}

void HomeViewModelTest::play(const QString& title, quint64 order)
{
    QVERIFY(m_player->tracks.recordPlayback(lmp::core::catalogSourceKey(m_player->song(title)), order).isOk());
}

QStringList HomeViewModelTest::sectionKeys() const
{
    QStringList keys;
    lmp::ui::HomeSectionListModel* sections = m_home->sections();
    for (int row = 0; row < sections->count(); ++row) {
        keys.append(sections->index(row).data(lmp::ui::HomeSectionListModel::KeyRole).toString());
    }
    return keys;
}

Track HomeViewModelTest::stored(const QString& title)
{
    lmp::core::db::TrackQuery query;
    query.searchText = title;
    const QList<Track> found = m_queries->loadTracksForQuery(query);
    return found.isEmpty() ? Track{} : found.constFirst();
}

void HomeViewModelTest::greetingFollowsTheHour()
{
    QCOMPARE(HomeViewModel::greetingTimeFor(3), QStringLiteral("moon"));
    QCOMPARE(HomeViewModel::greetingTimeFor(4), QStringLiteral("sunrise"));
    QCOMPARE(HomeViewModel::greetingTimeFor(12), QStringLiteral("sun"));
    QCOMPARE(HomeViewModel::greetingTimeFor(17), QStringLiteral("sunset"));
    QCOMPARE(HomeViewModel::greetingTimeFor(22), QStringLiteral("moon"));
    QCOMPARE(m_home->salutation(), QStringLiteral("Good morning"));
    QSignalSpy changed(m_home.get(), &HomeViewModel::greetingChanged);
    m_now.setTime(QTime(18, 30));
    m_home->refreshGreeting();
    QCOMPARE(changed.count(), 1);
    QCOMPARE(m_home->salutation(), QStringLiteral("Good evening"));
    m_home->refreshGreeting();
    QCOMPARE(changed.count(), 1);
}

void HomeViewModelTest::emptyLibraryHasNoSections()
{
    m_home->refresh();
    QVERIFY(m_home->empty());
    QVERIFY(sectionKeys().isEmpty());
    QVERIFY(!m_home->hasHero());
}

void HomeViewModelTest::sectionsFollowTheLibrary()
{
    addSong(QStringLiteral("One"), QStringLiteral("Night Owls"), QStringLiteral("Rock"));
    addSong(QStringLiteral("Two"), QStringLiteral("Canyon"), QStringLiteral("Ambient"));
    m_home->refresh();
    QVERIFY(!m_home->empty());
    // Nothing played or liked yet: the mixes and Recently Added. Recently
    // Added's system playlist is the one shortcut, so the hero shows.
    QCOMPARE(sectionKeys(), (QStringList{QStringLiteral("hero"), QStringLiteral("mixes"), QStringLiteral("recentlyAdded")}));
    lmp::ui::HomeSectionListModel* sections = m_home->sections();
    QCOMPARE(sections->index(1).data(lmp::ui::HomeSectionListModel::TierRole).toString(), QStringLiteral("For you"));
    QCOMPARE(sections->index(2).data(lmp::ui::HomeSectionListModel::TierRole).toString(),
             QStringLiteral("From your library"));
    QCOMPARE(sections->index(1).data(lmp::ui::HomeSectionListModel::CapabilityRole).toString(), QStringLiteral("local"));
    lmp::ui::HomeMixListModel* mixes = m_home->mixes();
    QCOMPARE(mixes->count(), 9);
    // A mix goes by the genre that drives it, if any.
    const auto textOf = [mixes](int row, lmp::ui::HomeMixListModel::Role role) {
        return mixes->index(row).data(role).toString();
    };
    const QSet<QString> genres{QStringLiteral("Rock"), QStringLiteral("Ambient")};
    QCOMPARE((QSet<QString>{textOf(0, lmp::ui::HomeMixListModel::TitleRole),
                            textOf(1, lmp::ui::HomeMixListModel::TitleRole)}), genres);
    QCOMPARE(textOf(0, lmp::ui::HomeMixListModel::LabelRole), QStringLiteral("Daily mix"));
    QCOMPARE(textOf(2, lmp::ui::HomeMixListModel::TitleRole), QStringLiteral("Daily Mix 3"));
    QCOMPARE(textOf(2, lmp::ui::HomeMixListModel::LabelRole), QString());
    // Each in silk of its own.
    QList<lmp::ui::SilkLook> looks;
    for (int row = 0; row < mixes->count(); ++row) {
        const auto look = mixes->index(row).data(lmp::ui::HomeMixListModel::SilkRole).value<lmp::ui::SilkLook>();
        QVERIFY(!looks.contains(look));
        looks.append(look);
    }

    // Silk in a cover's colour keeps white words readable, also a glaring or a grey one.
    for (const lmp::core::AccentRgb accent : {lmp::core::AccentRgb{255, 230, 0}, {0, 255, 200}, {128, 128, 128}}) {
        const lmp::ui::SilkLook look = lmp::ui::SilkLook::inColour(accent);
        QVERIFY(look.deep.lightness() < look.body.lightness());
        QVERIFY(look.light.lightness() < 170);
    }

    // Three songs played: Most Played shows; a like brings Liked Songs.
    addSong(QStringLiteral("Three"), QStringLiteral("Canyon"), QStringLiteral("Ambient"));
    play(QStringLiteral("One"), 1);
    play(QStringLiteral("Two"), 2);
    play(QStringLiteral("Three"), 3);
    QVERIFY(m_actions->toggleLike(stored(QStringLiteral("One"))).value_or(false));
    m_home->refresh();
    QCOMPARE(sectionKeys(), (QStringList{QStringLiteral("hero"), QStringLiteral("mixes"), QStringLiteral("listenAgain"),
                                         QStringLiteral("mostPlayed"), QStringLiteral("liked"),
                                         QStringLiteral("recentlyAdded")}));
    // Only the first section of a tier carries its label.
    QVERIFY(sections->index(2).data(lmp::ui::HomeSectionListModel::TierRole).toString().isEmpty());
    QCOMPARE(sections->index(3).data(lmp::ui::HomeSectionListModel::TierRole).toString(),
             QStringLiteral("From your library"));
}

void HomeViewModelTest::heroIsTheLastPlay()
{
    addSong(QStringLiteral("Old"), QStringLiteral("A"), {});
    addSong(QStringLiteral("New"), QStringLiteral("B"), {});
    play(QStringLiteral("Old"), 1);
    play(QStringLiteral("New"), 2);
    m_home->refresh();
    QVERIFY(m_home->hasHero());
    QCOMPARE(m_home->heroTitle(), QStringLiteral("New"));
    QCOMPARE(m_home->heroArtist(), QStringLiteral("B"));
    // A song from this PC has no related songs to ask for.
    QVERIFY(!m_home->heroHasRadio());
    // Listen Again holds the rest, not the hero again.
    QCOMPARE(m_home->listenAgain()->count(), 1);
    QCOMPARE(m_home->listenAgain()->trackAt(0).title, QStringLiteral("Old"));
    m_home->playHero();
    settle();
    QCOMPARE(lastOpenedTitle(m_player->audio), QStringLiteral("New"));
}

void HomeViewModelTest::heroFollowsANewPlay()
{
    addSong(QStringLiteral("Old"), QStringLiteral("A"), {});
    addSong(QStringLiteral("New"), QStringLiteral("B"), {});
    play(QStringLiteral("Old"), 1);
    play(QStringLiteral("New"), 2);
    m_home->refresh();
    QCOMPARE(m_home->heroTitle(), QStringLiteral("New"));
    // A play started while Home is open (here or from a remote) reaches the
    // history: the hero and Listen Again follow without Home being reopened.
    QSignalSpy changed(m_home.get(), &HomeViewModel::contentChanged);
    play(QStringLiteral("Old"), 3);
    emit m_controller->playRecorded(m_player->song(QStringLiteral("Old")));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(m_home->heroTitle(), QStringLiteral("Old"));
    QCOMPARE(m_home->listenAgain()->count(), 1);
    QCOMPARE(m_home->listenAgain()->trackAt(0).title, QStringLiteral("New"));
}

void HomeViewModelTest::shortcutsAreWholeRows()
{
    for (const QString& title : {QStringLiteral("One"), QStringLiteral("Two")}) {
        addSong(title, QStringLiteral("A"), {});
    }
    // Recently Added plus four playlists with songs, one without: five, cut to three.
    for (int index = 0; index < 4; ++index) {
        QVERIFY(m_actions->addToNewPlaylist(stored(QStringLiteral("One")), QStringLiteral("P%1").arg(index)));
    }
    QVERIFY(m_collectionActions->createPlaylist(QStringLiteral("Empty")));
    m_home->refresh();
    QCOMPARE(m_home->quickTiles()->count(), 3);
    QCOMPARE(m_home->quickTiles()->cardAt(0).key, QStringLiteral("smart-recent"));
    QCOMPARE(m_home->quickTiles()->cardAt(1).kind, QStringLiteral("playlist"));
    m_home->playQuickTile(1);
    settle();
    QCOMPARE(lastOpenedTitle(m_player->audio), QStringLiteral("One"));
}

void HomeViewModelTest::playlistPopupOffersTheNewestEight()
{
    addSong(QStringLiteral("One"), QStringLiteral("A"), {});
    addSong(QStringLiteral("Two"), QStringLiteral("A"), {});
    for (int index = 0; index < 9; ++index) {
        QVERIFY(m_actions->addToNewPlaylist(stored(QStringLiteral("One")), QStringLiteral("P%1").arg(index)));
    }
    m_menu->prepare(stored(QStringLiteral("Two")), {});
    m_menu->trigger(QStringLiteral("playlist"));
    const QVariantList choices = m_menu->playlistChoices();
    QCOMPARE(choices.size(), 8);
    QCOMPARE(choices.first().toMap().value(QStringLiteral("count")).toInt(), 1);
    // Only an offered playlist takes the song.
    const QString key = choices.first().toMap().value(QStringLiteral("key")).toString();
    m_menu->addToPlaylist(QStringLiteral("playlist:unknown"));
    m_menu->addToPlaylist(key);
    m_menu->trigger(QStringLiteral("playlist"));
    QCOMPARE(m_menu->playlistChoices().first().toMap().value(QStringLiteral("count")).toInt(), 2);
    // A blank name makes nothing.
    m_menu->createPlaylist(QStringLiteral("   "));
    QCOMPARE(m_actions->playlists().size(), 9);
}

void HomeViewModelTest::mixesAreRemadeOnlyOnANewDay()
{
    addSong(QStringLiteral("One"), QStringLiteral("A"), QStringLiteral("Rock"));
    QSignalSpy remade(m_mixes.get(), &lmp::core::HomeMixService::mixesChanged);
    m_home->refresh();
    QCOMPARE(remade.count(), 1);
    // Plays later the same day leave the mixes alone.
    addSong(QStringLiteral("Two"), QStringLiteral("B"), QStringLiteral("Rock"));
    m_home->refresh();
    QCOMPARE(remade.count(), 1);
    QCOMPARE(m_mixes->mix(QStringLiteral("fresh"))->tracks.size(), 1);
    // The next day they are made again from the library.
    m_today = m_today.addDays(1);
    m_home->refresh();
    QCOMPARE(remade.count(), 2);
    QCOMPARE(m_mixes->mix(QStringLiteral("fresh"))->tracks.size(), 2);
}

void HomeViewModelTest::accountMixesAreDerivedOncePerChange()
{
    Track song;
    song.remoteId = QStringLiteral("account-1");
    song.title = QStringLiteral("One");
    song.artist = QStringLiteral("A");
    song.sourceUrl = QStringLiteral("https://music.example.test/account-1");
    lmp::core::home::HomeLibrary account;
    account.liked = {song};
    m_mixes->setAccountSource([&account]() { return std::optional(account); });
    QSignalSpy remade(m_mixes.get(), &lmp::core::HomeMixService::mixesChanged);

    m_mixes->refresh(true);
    QCOMPARE(remade.count(), 1);
    const QList<lmp::core::HomeMix> first = m_mixes->mixes();
    // Asked again, even forced, about the same songs: nothing to make.
    m_mixes->refresh(true);
    m_mixes->refresh();
    QCOMPARE(remade.count(), 1);

    // Another song: made again, and the result is what a fresh derivation gives.
    Track other = song;
    other.remoteId = QStringLiteral("account-2");
    other.sourceUrl = QStringLiteral("https://music.example.test/account-2");
    account.liked.append(other);
    m_mixes->refresh(true);
    QCOMPARE(remade.count(), 2);
    QCOMPARE(m_mixes->mix(QStringLiteral("daily1"))->tracks.size(), 2);
    QVERIFY(m_mixes->mixes().size() == first.size());
    m_mixes->setAccountSource({});
}

void HomeViewModelTest::cardsPlayAndOpen()
{
    addSong(QStringLiteral("One"), QStringLiteral("A"), {});
    addSong(QStringLiteral("Two"), QStringLiteral("B"), {});
    m_home->refresh();
    m_home->playMix(0);
    settle();
    QVERIFY(!lastOpenedTitle(m_player->audio).isEmpty());

    // The mix menu: Play now, Play next, Add to queue, Shuffle (Download and
    // Share join where they exist); a click on the card opens the mix.
    m_home->prepareMixMenu(0);
    QCOMPARE(m_home->cardMenu()->idAt(0), QStringLiteral("play"));
    QCOMPARE(m_home->cardMenu()->idAt(3), QStringLiteral("shuffle"));
    QCOMPARE(m_home->cardMenu()->count(), 4);
    m_home->triggerCardMenu(QStringLiteral("open"));
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Collection);
    QCOMPARE(m_navigator->current().param(QStringLiteral("kind")), QStringLiteral("mix"));
    // The mix's page shows its songs and name.
    QCOMPARE(m_collection->title(), QStringLiteral("Daily Mix 1"));
    QCOMPARE(m_collection->eyebrow(), QStringLiteral("AUTO PLAYLIST"));
    QCOMPARE(m_collection->songCount(), 2);
    m_collection->setFindText(QStringLiteral("Two"));
    QCOMPARE(m_collection->tracks()->count(), 1);

    m_home->seeAll(QStringLiteral("recentlyAdded"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("smart-recent"));
    m_home->seeAll(QStringLiteral("mixes"));
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Library);
    // openAutoMixes: the playlists tab on Auto mixes.
    QCOMPARE(m_navigator->current().param(QStringLiteral("filter")), QStringLiteral("auto"));
}

void HomeViewModelTest::catalogRetriesBackOffToFiveMinutes()
{
    using std::chrono::milliseconds;
    QCOMPARE(lmp::ui::nextCatalogRetryDelay(milliseconds(0)), milliseconds(30'000));
    QCOMPARE(lmp::ui::nextCatalogRetryDelay(milliseconds(30'000)), milliseconds(60'000));
    QCOMPARE(lmp::ui::nextCatalogRetryDelay(milliseconds(240'000)), milliseconds(300'000));
    QCOMPARE(lmp::ui::nextCatalogRetryDelay(milliseconds(300'000)), milliseconds(300'000));
}

void HomeViewModelTest::aSingleOnHomePlaysItsSong()
{
    using lmp::test::FakeHttpTransport;
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Account));
    lmp::core::db::AccountOutboxRepository outbox(m_modes->library.database());
    FakePlaybackClock clock;
    lmp::core::account::MusicSyncService sync({.transport = m_modes->session.client,
                                               .session = m_modes->session.service,
                                               .mode = m_modes->modes,
                                               .accounts = m_modes->accounts,
                                               .outbox = outbox,
                                               .settings = m_modes->session.settings,
                                               .gate = m_modes->session.gate,
                                               .clock = clock,
                                               .nowUtc = [] { return QStringLiteral("2026-11-25T10:00:00Z"); }});
    lmp::core::catalog::CatalogClient client(m_modes->session.client);
    lmp::core::catalog::CatalogService catalog({client, m_modes->session.service, m_modes->accounts,
                                                m_modes->session.settings, clock, lmp::test::testTags()});
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .catalog = &catalog,
                        .mode = &m_modes->modes,
                        .sync = &sync,
                        .session = &m_modes->session.service});
    const auto release = [](const QString& id, lmp::core::catalog::ReleaseKind kind) {
        lmp::core::catalog::CatalogItem item;
        item.catalogId = id;
        item.type = lmp::core::catalog::ResourceType::Album;
        item.title = QStringLiteral("Release ") + id;
        item.releaseKind = kind;
        return item;
    };
    const QString shelf = QStringLiteral("catalog:recently-added");
    home.catalogShelf(shelf)->setItems({release(QStringLiteral("one"), lmp::core::catalog::ReleaseKind::Single),
                                        release(QStringLiteral("two"), lmp::core::catalog::ReleaseKind::Single),
                                        release(QStringLiteral("album"), lmp::core::catalog::ReleaseKind::None)});
    const auto answer = [](const QString& id, int songs) {
        QStringList tracks;
        for (int n = 1; n <= songs; ++n) {
            tracks.append(QStringLiteral(R"({"resourceType":"song","id":"%1-%2","catalogId":"%1-%2","title":"Song %2",)"
                                         R"("artistName":"A","sourceUrl":"https://music.example.test/%1-%2"})")
                              .arg(id)
                              .arg(n));
        }
        return FakeHttpTransport::ok(QStringLiteral(R"({"album":{"resourceType":"album","catalogId":"%1","title":"T"},"tracks":[%2]})")
                                         .arg(id, tracks.join(QLatin1Char(',')))
                                         .toUtf8());
    };
    m_modes->session.transport.script(QStringLiteral("/v1/music/catalog/albums/one"), answer(QStringLiteral("one"), 1));
    m_modes->session.transport.script(QStringLiteral("/v1/music/catalog/albums/two"), answer(QStringLiteral("two"), 2));
    const qsizetype depth = m_navigator->depth();

    // The single's one song plays, and Home stays.
    home.playCatalogCard(shelf, 0);
    QTRY_VERIFY(m_controller->currentTrack().has_value());
    QCOMPARE(m_controller->currentTrack()->title, QStringLiteral("Song 1"));
    QCOMPARE(m_navigator->depth(), depth);

    // A single of two songs opens its page, as an album does.
    home.playCatalogCard(shelf, 1);
    QTRY_COMPARE(m_navigator->depth(), depth + 1);
    home.playCatalogCard(shelf, 2);
    QCOMPARE(m_navigator->depth(), depth + 2);
}

void HomeViewModelTest::everyCountryHasAPage()
{
    const QTemporaryDir folder;
    const auto write = [&folder](const QString& name, const QByteArray& content) {
        QFile file(folder.filePath(name));
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
    };
    QVERIFY(write(QStringLiteral("daily.json"), lmp::test::dailyListsJson()));
    QVERIFY(write(QStringLiteral("daily-in.json"), lmp::test::countryListsJson()));
    lmp::core::melometa::DailyListsStore lists(folder.filePath(QStringLiteral("daily.json")));
    lmp::ui::WorldPagesViewModel world({.lists = lists,
                                        .actions = *m_actions,
                                        .player = *m_controller,
                                        .trackMenu = *m_menu,
                                        .navigator = *m_navigator});

    // The whole world, then the countries by name.
    m_navigator->push(Route(Route::Kind::AroundTheWorld));
    QTRY_COMPARE(world.countries()->count(), 3);
    QCOMPARE(world.countries()->codeAt(0), QString(lmp::core::melometa::HomeCountry::Worldwide));
    QCOMPARE(world.countries()->codeAt(1), QStringLiteral("br"));
    QCOMPARE(world.countries()->codeAt(2), QStringLiteral("in"));

    world.openCountry(2);
    QCOMPARE(world.countryName(), QStringLiteral("India"));
    QTRY_COMPARE(world.topSongs()->count(), 1);
    QCOMPARE(world.popularArtists()->count(), 1);
    QCOMPARE(world.newReleases()->count(), 0);
    QVERIFY(world.error().isEmpty());

    // Its lists in full are its own, not Home's.
    world.seeAllSongs();
    QCOMPARE(m_navigator->current().param(QStringLiteral("country")), QStringLiteral("in"));

    // Named, but its file has not come: never the world's under its name.
    m_navigator->push(lmp::ui::catalog_routes::routeForCountry(QStringLiteral("br")));
    QCOMPARE(world.topSongs()->count(), 0);
    QTRY_VERIFY(!world.error().isEmpty());

    m_navigator->push(lmp::ui::catalog_routes::routeForCountry(lmp::core::melometa::HomeCountry::Worldwide));
    QTRY_COMPARE(world.topSongs()->count(), 5);
    QCOMPARE(world.countryName(), QStringLiteral("Worldwide"));
    QVERIFY(world.error().isEmpty());
}

void HomeViewModelTest::aCountrysPageWaitsForItsLists()
{
    const QTemporaryDir folder;
    const auto write = [&folder](const QString& name, const QByteArray& content) {
        QFile file(folder.filePath(name));
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
    };
    QVERIFY(write(QStringLiteral("daily.json"), lmp::test::dailyListsJson()));
    lmp::core::melometa::DailyListsStore lists(folder.filePath(QStringLiteral("daily.json")));
    QPromise<void> fetched;
    fetched.start();
    lmp::ui::WorldPagesViewModel world({.lists = lists,
                                        .actions = *m_actions,
                                        .player = *m_controller,
                                        .trackMenu = *m_menu,
                                        .navigator = *m_navigator,
                                        .fetchCountry = [&fetched](const QString&) { return fetched.future(); }});

    // No complaint while they are on their way.
    m_navigator->push(lmp::ui::catalog_routes::routeForCountry(QStringLiteral("in")));
    QTest::qWait(100);
    QVERIFY(world.error().isEmpty());
    QVERIFY(world.loading());
    QCOMPARE(world.topSongs()->count(), 0);

    QVERIFY(write(QStringLiteral("daily-in.json"), lmp::test::countryListsJson()));
    fetched.finish();
    QTRY_COMPARE(world.topSongs()->count(), 1);
    QVERIFY(world.error().isEmpty());
    QVERIFY(!world.loading());

    // They came to nothing.
    m_navigator->push(lmp::ui::catalog_routes::routeForCountry(QStringLiteral("br")));
    QVERIFY(world.loading());
    QTRY_VERIFY(!world.error().isEmpty());
    QVERIFY(!world.loading());
}

namespace {

// The world's charts on Home, each as "<what>, <whose>".
[[nodiscard]] QStringList chartsOn(HomeViewModel& home)
{
    using Model = lmp::ui::ChartCardModel;
    QStringList charts;
    const Model* model = home.chartRow(lmp::ui::WorldHome::TopCharts);
    for (int row = 0; row < model->count(); ++row) {
        const QModelIndex index = model->index(row);
        charts.append(index.data(Model::KindLabelRole).toString() + QStringLiteral(", ")
                      + index.data(Model::NameRole).toString());
    }
    return charts;
}

// The tiers, each with the title of its first section.
[[nodiscard]] QStringList tiersOf(HomeViewModel& home)
{
    using Model = lmp::ui::HomeSectionListModel;
    QStringList tiers;
    for (int row = 0; row < home.sections()->count(); ++row) {
        const QModelIndex index = home.sections()->index(row);
        const QString title = index.data(Model::TitleRole).toString();
        if (const QString tier = index.data(Model::TierRole).toString(); !tier.isEmpty()) {
            tiers.append(title.isEmpty() ? tier : tier + QStringLiteral(": ") + title);
        }
    }
    return tiers;
}

} // namespace

void HomeViewModelTest::melometaShowsTheWorldsMusic()
{
    const QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("daily.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::dailyListsJson());
    file.close();
    QFile countryFile(folder.filePath(QStringLiteral("daily-in.json")));
    QVERIFY(countryFile.open(QIODevice::WriteOnly));
    countryFile.write(lmp::test::countryListsJson());
    countryFile.close();
    lmp::test::FakeHttpTransport network;
    lmp::core::melometa::HomeCountry country(m_player->settings, network);
    lmp::core::melometa::DailyListsStore lists(path, [&country] { return country.wanted(); });
    lmp::core::melometa::SongListStore songList(folder.filePath(QStringLiteral("songs.bin")));
    lmp::core::melometa::MelometaClient client(
        {.musicBrainz = network, .listenBrainz = network, .wikimedia = network, .lrclib = network});
    lmp::core::melometa::SimilarSongs similar(songList, client);
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .mode = &m_modes->modes,
                        .dailyLists = &lists,
                        .homeCountry = &country,
                        .similarSongs = &similar});

    // An empty library no longer means an empty Home.
    home.refresh();
    QTRY_VERIFY(!home.worldLoading());
    QCOMPARE(home.sections()->count(), 6);
    QVERIFY(!home.empty());
    QCOMPARE(home.catalogShelf(QStringLiteral("popular-artists"))->count(), 1);
    const QStringList worlds{QStringLiteral("Top songs, Worldwide"), QStringLiteral("Top albums, Worldwide")};
    const QStringList indias{QStringLiteral("Top songs, India"), QStringLiteral("Top albums, Worldwide")};
    QCOMPARE(chartsOn(home), worlds);

    // Another country, remembered; its missing section goes.
    QCOMPARE(home.worldCountry()->label(), QStringLiteral("Automatic (Worldwide)"));
    QCOMPARE(home.worldCountry()->choices().size(), 4);
    home.worldCountry()->setSearch(QStringLiteral("ind"));
    QCOMPARE(home.worldCountry()->choices().size(), 1);
    home.worldCountry()->choose(QStringLiteral("in"));
    QTRY_COMPARE(chartsOn(home), indias);
    QCOMPARE(home.worldCountry()->label(), QStringLiteral("India"));
    QCOMPARE(home.sections()->count(), 5);
    QCOMPARE(country.wanted(), QStringLiteral("in"));

    home.worldCountry()->choose(lmp::core::melometa::HomeCountry::Worldwide);
    QTRY_COMPARE(chartsOn(home), worlds);
    QCOMPARE(home.worldCountry()->label(), QStringLiteral("Worldwide"));

    // Automatic follows the connection's country once it is known.
    home.worldCountry()->choose(lmp::core::melometa::HomeCountry::Automatic);
    QVERIFY(network.answer(QStringLiteral("/cdn-cgi/trace"),
                           lmp::core::net::HttpResponse{.status = 200, .headers = {}, .body = "loc=IN\n"}));
    QTRY_COMPARE(chartsOn(home), indias);
    QCOMPARE(home.worldCountry()->label(), QStringLiteral("Automatic (India)"));

    home.openGenre(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("genre-hip-hop"));
    home.openDecade(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("decade-1980s"));

    // A chart opens the whole list it stands for.
    home.openChart(lmp::ui::WorldHome::TopCharts, 0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("top-songs"));
    home.openChart(lmp::ui::WorldHome::TopCharts, 1);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("popular-albums"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("title")), QStringLiteral("Top albums"));
    home.seeAll(lmp::ui::WorldHome::TopCharts);
    QCOMPARE(m_navigator->current().param(QStringLiteral("section")), QStringLiteral("world"));
    QCOMPARE(home.chartsTitle(lmp::ui::WorldHome::TopCharts), QStringLiteral("Top charts"));

    // Home has room for some of them; each has a page with all.
    home.seeAll(lmp::ui::WorldHome::Genres);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Genres);
    home.seeAll(lmp::ui::WorldHome::Moods);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Moods);
    home.seeAll(lmp::ui::WorldHome::Decades);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Decades);

    // Another source has none of it.
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::LocalOnly));
    QTRY_COMPARE(home.sections()->count(), 0);
    QCOMPARE(chartsOn(home), QStringList{});
    QVERIFY(home.empty());
}

void HomeViewModelTest::playbackAddonsBringTheirRows()
{
    using lmp::test::FakeHttpTransport;
    using lmp::test::ModeServiceFixture;
    FakeHttpTransport& network = m_modes->session.transport;
    FakePlaybackClock clock;
    lmp::core::addon::AddonHomeRows rows({m_modes->addons, m_modes->addonClient, m_modes->modes, clock});
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .mode = &m_modes->modes,
                        .addonRows = &rows});
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));

    QByteArrayList songs;
    for (int number = 1; number <= 20; ++number) {
        songs.append(R"({"id":")" + QByteArray::number(number) + R"(","title":"Song )" + QByteArray::number(number)
                     + R"(","artists":["Example Artist"]})");
    }
    network.script(QStringLiteral("/manifest"), FakeHttpTransport::ok(
        R"({"name":"Attic","contract":1,"capabilities":["match","stream","home"]})"));
    network.script(QStringLiteral("/v1/match"), FakeHttpTransport::failed(lmp::core::FailureKind::InvalidResponse, 400));
    network.script(QStringLiteral("/v1/home"), FakeHttpTransport::ok(
        R"({"rows":[{"id":"new","title":"New here","songs":[)" + songs.join(',') + "]}]}"));
    QVERIFY(ModeServiceFixture::outcomeOf(
                m_modes->addons.add(QStringLiteral("http://127.0.0.1:4680"), QStringLiteral("key"))).has_value());

    // An empty library no longer means an empty Home, and Melometa is not needed.
    QTRY_COMPARE(home.sections()->count(), 1);
    QVERIFY(!home.empty());
    const QString key = rows.rows().first().key;
    lmp::ui::TrackListModel* shelf = home.addonSongs(key);
    QVERIFY(shelf != nullptr);
    QCOMPARE(shelf->count(), HomeViewModel::ShelfLength);

    // Liked and played as any other song; its artist and album have no page.
    home.likeSong(key, 0);
    QVERIFY(shelf->trackAt(0).liked);
    m_modes->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    home.playSong(key, 1);
    QCOMPARE(m_controller->currentTrack()->title, QStringLiteral("Song 2"));
    home.prepareSongMenu(key, 1);
    for (const lmp::ui::MenuItemListModel::Item& item : m_menu->menu()->items()) {
        QVERIFY(item.id != QStringLiteral("artist") && item.id != QStringLiteral("album"));
    }
    home.seeAll(key);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Shelf);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), key);

    // Below the user's own rows.
    addSong(QStringLiteral("Mine"), QStringLiteral("Somebody"), QStringLiteral("Pop"));
    play(QStringLiteral("Mine"), 1);
    addSong(QStringLiteral("Mine too"), QStringLiteral("Somebody"), QStringLiteral("Pop"));
    play(QStringLiteral("Mine too"), 2);
    home.refresh();
    QStringList keys;
    for (int row = 0; row < home.sections()->count(); ++row) {
        keys.append(home.sections()->index(row).data(lmp::ui::HomeSectionListModel::KeyRole).toString());
    }
    QVERIFY(keys.contains(QStringLiteral("listenAgain")));
    QCOMPARE(keys.indexOf(key), keys.indexOf(QStringLiteral("listenAgain")) + 1);
    QVERIFY(keys.indexOf(key) < keys.indexOf(QStringLiteral("recentlyAdded")));

    // Switched off, its row goes at once.
    m_modes->addons.setEnabled(m_modes->addons.addons().first().id, false);
    QVERIFY(home.addonSongs(key) == nullptr);
    QCOMPARE(home.sections()->count(), keys.size() - 1);
}

void HomeViewModelTest::musicChosenForTheListenerComesFirst()
{
    namespace addon = lmp::core::addon;
    using lmp::test::FakeHttpTransport;
    FakeHttpTransport& network = m_modes->session.transport;
    addon::AddonRadio radio({.addons = m_modes->addons, .client = m_modes->addonClient, .country = [] { return QString(); }});
    addon::AddonPages pages({.addons = m_modes->addons, .client = m_modes->addonClient, .country = [] { return QString(); }});
    addon::PersonalRows personal({.addons = m_modes->addons,
                                  .radio = radio,
                                  .pages = pages,
                                  .today = [this] { return m_today; },
                                  .library = [] { return QList<Track>(); }});
    connect(&personal, &addon::PersonalRows::mixesChanged, m_mixes.get(),
            [this, &personal] { m_mixes->setPersonalMixes(personal.mixes()); });
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));
    network.script(QStringLiteral("/v1/match"), FakeHttpTransport::failed(lmp::core::FailureKind::InvalidResponse, 400));
    QVERIFY(lmp::test::ModeServiceFixture::outcomeOf(
                m_modes->addons.add(addon::FoundAddon{QStringLiteral("Attic"), QStringLiteral("http://127.0.0.1:4680"),
                                                      addon::PlaysAnySong | addon::AddonAbility::Radio, {}},
                                    QStringLiteral("key")))
                .has_value());
    for (const QString& title : {QStringLiteral("Mine"), QStringLiteral("Mine too")}) {
        addSong(title, QStringLiteral("Somebody"), QStringLiteral("Pop"));
        play(title, static_cast<quint64>(m_added));
    }

    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .mode = &m_modes->modes,
                        .personalRows = &personal});
    home.refresh();
    const QByteArray songs =
        R"({"songs":[{"id":"a","title":"Song A","artists":["One"]},{"id":"b","title":"Song B","artists":["Two"]}]})";
    const QString path = QStringLiteral("/v1/radio");
    while (network.waitingCount(path) > 0) {
        QVERIFY(network.answer(path, FakeHttpTransport::ok(songs)));
        QCoreApplication::processEvents();
    }

    const QString key = QStringLiteral("personal:similar-songs");
    QStringList keys;
    for (int row = 0; row < home.sections()->count(); ++row) {
        keys.append(home.sections()->index(row).data(lmp::ui::HomeSectionListModel::KeyRole).toString());
    }
    QCOMPARE(keys.indexOf(key), keys.indexOf(QStringLiteral("listenAgain")) + 1);
    QCOMPARE(home.addonSongs(key)->count(), 2);
    QCOMPARE(home.sections()->index(static_cast<int>(keys.indexOf(key))).data(lmp::ui::HomeSectionListModel::TitleRole).toString(),
             QStringLiteral("More like Mine too"));

    // The mix made for them stands before the library's, and opens.
    const lmp::core::HomeMix first = m_mixes->mixes().first();
    QCOMPARE(first.id, QStringLiteral("personal:discovery"));
    QVERIFY(m_mixes->mixes().size() > 1);
    QCOMPARE(m_mixes->mix(first.id)->tracks.size(), 2);

    // Another source knows none of it.
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::LocalOnly));
    QTRY_VERIFY(home.addonSongs(key) == nullptr);
    QVERIFY(m_mixes->mixes().first().id != QLatin1StringView("personal:discovery"));
}

namespace {

// Lists that come when the test says so.
class HeldLists final : public lmp::core::melometa::DailyListsSource {
public:
    using Lists = lmp::core::Result<lmp::core::melometa::DailyLists>;

    [[nodiscard]] QFuture<Lists> load() override
    {
        QPromise<Lists>& answer = m_asked.emplace_back();
        answer.start();
        return answer.future();
    }
    [[nodiscard]] QFuture<Lists> load(const QString&) override { return load(); }

    void answer(const Lists& lists)
    {
        for (QPromise<Lists>& asked : std::exchange(m_asked, {})) {
            asked.addResult(lists);
            asked.finish();
        }
    }

private:
    std::vector<QPromise<Lists>> m_asked;
};

[[nodiscard]] lmp::core::catalog::CatalogItem albumCard(const QString& title)
{
    lmp::core::catalog::CatalogItem item;
    item.type = lmp::core::catalog::ResourceType::Album;
    item.catalogId = title;
    item.title = title;
    return item;
}

// Melometa's part of Home and what it reads.
struct WorldParts {
    explicit WorldParts(lmp::core::SettingsStore& settings)
        : country(settings, network)
        , songList(folder.filePath(QStringLiteral("songs.bin")))
        , client({.musicBrainz = network, .listenBrainz = network, .wikimedia = network, .lrclib = network})
        , similar(songList, client)
    {
    }

    const QTemporaryDir folder;
    lmp::test::FakeHttpTransport network;
    lmp::core::melometa::HomeCountry country;
    HeldLists lists;
    lmp::core::melometa::SongListStore songList;
    lmp::core::melometa::MelometaClient client;
    lmp::core::melometa::SimilarSongs similar;
};

} // namespace

void HomeViewModelTest::whatIsToComeHasItsPlace()
{
    WorldParts parts(m_player->settings);
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .mode = &m_modes->modes,
                        .dailyLists = &parts.lists,
                        .homeCountry = &parts.country,
                        .similarSongs = &parts.similar});
    home.open();
    lmp::ui::HomeSectionListModel* sections = home.sections();
    const auto rowOf = [sections](const QString& key) {
        for (int row = 0; row < sections->count(); ++row) {
            if (sections->index(row).data(lmp::ui::HomeSectionListModel::KeyRole).toString() == key) {
                return row;
            }
        }
        return -1;
    };
    const auto isPending = [sections](int row) {
        return sections->index(row).data(lmp::ui::HomeSectionListModel::PendingRole).toBool();
    };
    // Every list has its place and its name, and the page is not called empty.
    QCOMPARE(sections->count(), 6);
    QVERIFY(!home.empty());
    QVERIFY(home.worldLoading());
    const int releases = rowOf(QStringLiteral("new-releases"));
    QVERIFY(releases >= 0 && isPending(releases));
    QCOMPARE(sections->index(releases).data(lmp::ui::HomeSectionListModel::TitleRole).toString(),
             QStringLiteral("New Albums"));

    // The list takes that place; those that did not come give theirs up.
    QSignalSpy inserted(sections, &QAbstractItemModel::rowsInserted);
    QSignalSpy resets(sections, &QAbstractItemModel::modelReset);
    lmp::core::melometa::DailyLists lists = lmp::core::melometa::DailyLists::named();
    lists.newReleases.items = {albumCard(QStringLiteral("One"))};
    lists.popularAlbums.items = {albumCard(QStringLiteral("Two"))};
    parts.lists.answer(lists);
    QTRY_COMPARE(sections->count(), 2);
    QVERIFY(!isPending(0) && !isPending(1));
    QCOMPARE(rowOf(QStringLiteral("new-releases")), 0);
    QCOMPARE(inserted.count() + resets.count(), 0);
    QVERIFY(!home.worldLoading());

    // Read again, what is there stays.
    home.refresh();
    QCOMPARE(sections->count(), 2);
    QVERIFY(!isPending(0));
}

void HomeViewModelTest::nothingIsToComeForGood()
{
    WorldParts parts(m_player->settings);
    bool isDownloading = true;
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .mode = &m_modes->modes,
                        .dailyLists = &parts.lists,
                        .homeCountry = &parts.country,
                        .similarSongs = &parts.similar,
                        .listsToCome = [&isDownloading] { return isDownloading; }});
    home.open();
    parts.lists.answer(lmp::core::Failure::of(lmp::core::FailureKind::NotFound));
    QTest::qWait(20);
    // None on this PC yet, but they are being downloaded.
    QCOMPARE(home.sections()->count(), 6);

    isDownloading = false;
    home.followListsDownload();
    QCOMPARE(home.sections()->count(), 0);
    QVERIFY(home.empty());
}

void HomeViewModelTest::whatComesLateFollowsWhatIsThere()
{
    WorldParts parts(m_player->settings);
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));
    FakePlaybackClock clock;
    lmp::core::addon::AddonHomeRows rows({m_modes->addons, m_modes->addonClient, m_modes->modes, clock});
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .mode = &m_modes->modes,
                        .dailyLists = &parts.lists,
                        .homeCountry = &parts.country,
                        .similarSongs = &parts.similar,
                        .addonRows = &rows});
    const auto titles = [&home] {
        QStringList titles;
        for (int row = 0; row < home.sections()->count(); ++row) {
            titles.append(home.sections()->index(row).data(lmp::ui::HomeSectionListModel::TitleRole).toString());
        }
        return titles;
    };
    lmp::core::melometa::DailyLists lists = lmp::core::melometa::DailyLists::named();
    lists.newReleases.items = {albumCard(QStringLiteral("One"))};
    home.open();
    parts.lists.answer(lists);
    QTRY_COMPARE(titles(), QStringList{QStringLiteral("New Albums")});

    using lmp::test::FakeHttpTransport;
    FakeHttpTransport& network = m_modes->session.transport;
    network.script(QStringLiteral("/manifest"), FakeHttpTransport::ok(
        R"({"name":"Attic","contract":1,"capabilities":["match","stream","home"]})"));
    network.script(QStringLiteral("/v1/match"), FakeHttpTransport::failed(lmp::core::FailureKind::InvalidResponse, 400));
    network.script(QStringLiteral("/v1/home"), FakeHttpTransport::ok(
        R"({"rows":[{"id":"new","title":"New here","songs":[{"id":"a","title":"Blue Sky","artists":["One"]}]}]})"));
    QVERIFY(lmp::test::ModeServiceFixture::outcomeOf(
                m_modes->addons.add(QStringLiteral("http://127.0.0.1:4680"), QStringLiteral("key"))).has_value());
    QTRY_COMPARE(titles(), (QStringList{QStringLiteral("New Albums"), QStringLiteral("New here")}));
    parts.lists.answer(lists);
    QCOMPARE(titles(), (QStringList{QStringLiteral("New Albums"), QStringLiteral("New here")}));

    // An addon's own rows come after the app's sections on every visit.
    home.open();
    QCOMPARE(titles(), (QStringList{QStringLiteral("New Albums"), QStringLiteral("New here")}));
}

void HomeViewModelTest::lateMixesFollowTheOnesOnThePage()
{
    addSong(QStringLiteral("One"), QStringLiteral("Night Owls"), QStringLiteral("Rock"));
    m_home->open();
    const QString first = m_home->mixes()->idAt(0);
    const int count = m_home->mixes()->count();

    lmp::core::HomeMix discovery;
    discovery.id = QStringLiteral("personal:discovery");
    discovery.title = QStringLiteral("Discovery Mix");
    discovery.tracks = {m_player->song(QStringLiteral("New"))};
    m_mixes->setPersonalMixes({discovery});
    QCOMPARE(m_home->mixes()->count(), count + 1);
    QCOMPARE(m_home->mixes()->idAt(0), first);
    QCOMPARE(m_home->mixes()->idAt(count), discovery.id);

    m_home->open();
    QCOMPARE(m_home->mixes()->idAt(0), discovery.id);
}

namespace {

// Home while signed in to a server.
struct AccountParts {
    AccountParts(lmp::test::ModeServiceFixture& modes, PlayerFixture& player)
        : world(player.settings)
        , outbox(modes.library.database())
        , sync({.transport = modes.session.client,
                .session = modes.session.service,
                .mode = modes.modes,
                .accounts = modes.accounts,
                .outbox = outbox,
                .settings = modes.session.settings,
                .gate = modes.session.gate,
                .clock = clock,
                .nowUtc = [] { return QStringLiteral("2026-11-25T10:00:00Z"); }})
        , client(modes.session.client)
        , catalog({client, modes.session.service, modes.accounts, modes.session.settings, clock, lmp::test::testTags()})
    {
    }

    WorldParts world;
    FakePlaybackClock clock;
    lmp::core::db::AccountOutboxRepository outbox;
    lmp::core::account::MusicSyncService sync;
    lmp::core::catalog::CatalogClient client;
    lmp::core::catalog::CatalogService catalog;
};

const QString kDiscovery = QStringLiteral("/v1/music/catalog/discovery");

[[nodiscard]] QByteArray songItem(const QByteArray& id)
{
    return R"({"resourceType":"song","id":")" + id + R"(","catalogId":")" + id + R"(","title":"Song )" + id
        + R"(","artistName":"A","sourceUrl":"https://music.example.test/)" + id + R"("})";
}

[[nodiscard]] QByteArray cardItem(const QByteArray& type, const QByteArray& id, const QByteArray& more = {})
{
    return R"({"resourceType":")" + type + R"(","catalogId":")" + id + R"(","title":"Card )" + id + '"' + more + "}";
}

[[nodiscard]] QByteArray servedShelf(const QByteArray& id, const QByteArray& category, const QByteArray& type,
                                     const QByteArrayList& items, const QByteArray& more = {})
{
    const QByteArray about = category.isEmpty() ? QByteArray() : R"("category":")" + category + R"(",)";
    return R"({"id":")" + id + R"(",)" + about + more + R"("title":"SERVER )" + id + R"(","resourceType":")" + type
        + R"(","seeAll":true,"items":[)" + items.join(',') + "]}";
}

[[nodiscard]] lmp::test::FakeHttpTransport::Outcome discoveryOf(const QByteArrayList& shelves)
{
    return lmp::test::FakeHttpTransport::ok(R"({"shelves":[)" + shelves.join(',') + "]}");
}

[[nodiscard]] QList<std::pair<QString, QString>> titlesAndKinds(HomeViewModel& home)
{
    using Model = lmp::ui::HomeSectionListModel;
    QList<std::pair<QString, QString>> sections;
    const Model* model = home.sections();
    for (int row = 0; row < model->count(); ++row) {
        const QModelIndex index = model->index(row);
        sections.append({index.data(Model::TitleRole).toString(), index.data(Model::KindRole).toString()});
    }
    return sections;
}

} // namespace

void HomeViewModelTest::aServersHomeKeepsTheAppsDesign()
{
    using lmp::test::FakeHttpTransport;
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Account));
    AccountParts parts(*m_modes, *m_player);
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .catalog = &parts.catalog,
                        .mode = &m_modes->modes,
                        .sync = &parts.sync,
                        .session = &m_modes->session.service,
                        .dailyLists = &parts.world.lists,
                        .homeCountry = &parts.world.country,
                        .similarSongs = &parts.world.similar});

    // The server's order and titles, and what an addon linked there makes of
    // them, are not the app's.
    QByteArrayList songs;
    for (int number = 1; number <= 20; ++number) {
        songs.append(songItem(QByteArray::number(number)));
    }
    QByteArrayList shelves{
        servedShelf("albums", {}, "album", {cardItem("album", "own")}),
        servedShelf("x-odd", "other", "song", {songItem("odd")}),
        servedShelf("personal-similar", "for-you", "song", {songItem("similar")}),
        servedShelf("x-radio", "stations", "song", {songItem("radio")}),
        servedShelf("x-decades", "decades", "playlist", {cardItem("playlist", "d80")}),
        servedShelf("x-moods", "moods", "playlist", {cardItem("playlist", "chill"), cardItem("playlist", "party"),
                                                    cardItem("playlist", "calm", R"(,"opens":"playlists")")}),
        servedShelf("x-lands", "countries", "playlist", {cardItem("playlist", "land-in", R"(,"countryCode":"IN")")}),
        servedShelf("x-top", "top-songs", "song", songs, R"("country":"in",)"),
        servedShelf("x-genres", "genre-charts", "playlist", {cardItem("playlist", "tamil")}),
        servedShelf("x-hits", "biggest-hits", "playlist", {cardItem("playlist", "hits")}),
        servedShelf("x-new", "new-releases", "album", {cardItem("album", "fresh")}),
        servedShelf("x-songs", "new-songs", "song", {songItem("fresh")}),
    };
    m_modes->session.transport.script(kDiscovery, discoveryOf(shelves));
    home.open();
    const QList<std::pair<QString, QString>> expected{
        {QString(), QStringLiteral("welcome")},
        {QStringLiteral("SERVER personal-similar"), QStringLiteral("catalog")},
        {QStringLiteral("New Songs"), QStringLiteral("catalog")},
        {QStringLiteral("New Albums"), QStringLiteral("catalog")},
        {QStringLiteral("Biggest hits"), QStringLiteral("catalog")},
        {QStringLiteral("SERVER albums"), QStringLiteral("catalog")},
        {QStringLiteral("Moods"), QStringLiteral("moods")},
        {QStringLiteral("Decades"), QStringLiteral("decades")},
        {QStringLiteral("Around the world"), QStringLiteral("countries")},
        {QStringLiteral("Top charts"), QStringLiteral("charts")},
        {QStringLiteral("Live radio"), QStringLiteral("catalog")},
        {QStringLiteral("SERVER x-odd"), QStringLiteral("catalog")},
    };
    QTRY_COMPARE(titlesAndKinds(home), expected);
    QCOMPARE(tiersOf(home), (QStringList{QStringLiteral("For you"), QStringLiteral("New and trending: New Songs"),
                                         QStringLiteral("Explore: Moods")}));
    QCOMPARE(chartsOn(home), (QStringList{QStringLiteral("Top songs, India"), QStringLiteral("Top songs, Card tamil")}));
    QCOMPARE(home.worldMoods()->count(), 3);
    QCOMPARE(home.worldCountries()->index(0).data(lmp::ui::CountryCardModel::ArtistsRole).toString(), QString());
    // This one picks the country itself.
    QVERIFY(!home.worldCountry()->offered());

    // Tiles open the server's playlists.
    home.openMood(1);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::CatalogDetail);
    QCOMPARE(m_navigator->current().param(QStringLiteral("id")), QStringLiteral("party"));
    home.openMood(2);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Shelf);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("served-mood:calm"));
    home.openCountry(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("id")), QStringLiteral("land-in"));

    // A genre's chart is a playlist; the others open the whole list, under the
    // app's title, as "See all" does.
    home.openChart(lmp::ui::WorldHome::TopCharts, 1);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::CatalogDetail);
    QCOMPARE(m_navigator->current().param(QStringLiteral("id")), QStringLiteral("tamil"));
    home.openChart(lmp::ui::WorldHome::TopCharts, 0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("catalog:x-top"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("title")), QStringLiteral("Top songs"));
    home.seeAll(QStringLiteral("catalog:x-radio"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("title")), QStringLiteral("Live radio"));
    home.seeAll(QStringLiteral("catalog:albums"));
    QVERIFY(m_navigator->current().param(QStringLiteral("title")).isEmpty());

    // The page of all countries has the server's too.
    lmp::ui::WorldPagesViewModel world({.lists = parts.world.lists,
                                        .actions = *m_actions,
                                        .player = *m_controller,
                                        .trackMenu = *m_menu,
                                        .navigator = *m_navigator,
                                        .servedLists = [&home] { return home.servedLists(); }});
    home.seeAll(lmp::ui::WorldHome::Countries);
    QCOMPARE(world.countries()->count(), 1);
    QVERIFY(!world.loading());
    world.openCountry(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("id")), QStringLiteral("land-in"));

    // A server that takes a country leaves the choice to the app's Settings.
    m_modes->modes.setAccountServerFeatures(QStringList{QStringLiteral("catalog"), QStringLiteral("countries")});
    QTRY_VERIFY(home.worldCountry()->offered());

    // The addons' Home has nothing of it.
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));
    QCOMPARE(home.worldMoods()->count(), 0);
    QCOMPARE(chartsOn(home), QStringList{});
    QVERIFY(!home.servedLists().has_value());
}

void HomeViewModelTest::aServerWithoutCategoriesKeepsItsHome()
{
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Account));
    AccountParts parts(*m_modes, *m_player);
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .catalog = &parts.catalog,
                        .mode = &m_modes->modes,
                        .sync = &parts.sync,
                        .session = &m_modes->session.service,
                        .dailyLists = &parts.world.lists,
                        .homeCountry = &parts.world.country,
                        .similarSongs = &parts.world.similar});
    m_modes->session.transport.script(
        kDiscovery, discoveryOf({servedShelf("top-songs", {}, "song", {songItem("chart")}),
                                 servedShelf("new-releases", {}, "album", {cardItem("album", "one")}),
                                 servedShelf("moods", {}, "playlist", {cardItem("playlist", "chill")}),
                                 servedShelf("charts", {}, "song", {songItem("top")})}));
    home.open();
    const QList<std::pair<QString, QString>> expected{
        {QString(), QStringLiteral("welcome")},
        {QStringLiteral("SERVER new-releases"), QStringLiteral("catalog")},
        {QStringLiteral("SERVER moods"), QStringLiteral("catalog")},
        {QStringLiteral("SERVER charts"), QStringLiteral("catalog")},
        // The region's own chart is a card there, not a row.
        {QStringLiteral("Top charts"), QStringLiteral("charts")},
    };
    QTRY_COMPARE(titlesAndKinds(home), expected);
    QCOMPARE(home.chartRow(QStringLiteral("genreCharts"))->count(), 1);
}

void HomeViewModelTest::anAccountsHomeHasTheExploreTiles()
{
    using lmp::test::FakeHttpTransport;
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Account));
    AccountParts parts(*m_modes, *m_player);
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .catalog = &parts.catalog,
                        .mode = &m_modes->modes,
                        .sync = &parts.sync,
                        .session = &m_modes->session.service,
                        .dailyLists = &parts.world.lists,
                        .homeCountry = &parts.world.country,
                        .similarSongs = &parts.world.similar});
    const QByteArray singer = R"([{"provider":"tag-b","catalogId":"a","name":"Some Singer"}])";
    const auto tiles = [](const QByteArray& id, const QByteArray& tile) {
        return servedShelf(id, id, "playlist", {cardItem("playlist", tile, R"(,"opens":"playlists")")});
    };
    // The old row of playlists still comes, for older apps.
    m_modes->session.transport.script(
        kDiscovery,
        FakeHttpTransport::ok(R"({"shelves":[],"moodActivityShelf":)"
                              + servedShelf("mood-activity", {}, "playlist", {cardItem("playlist", "old")})
                              + R"(,"moodsShelf":)" + tiles("moods", "feel-good") + R"(,"genresShelf":)"
                              + tiles("genres", "pop")
                              + R"(,"decadesShelf":{"id":"decades","items":[{"decade":1980,"title":"1980s"}]})"
                              + R"(,"worldShelf":{"items":[{"country":"br","artists":)" + singer + "}]}}"));
    home.open();
    const QList<std::pair<QString, QString>> expected{
        {QString(), QStringLiteral("welcome")},
        {QStringLiteral("Moods"), QStringLiteral("moods")},
        {QStringLiteral("Genres"), QStringLiteral("genres")},
        {QStringLiteral("Decades"), QStringLiteral("decades")},
        {QStringLiteral("Around the world"), QStringLiteral("countries")},
    };
    QTRY_COMPARE(titlesAndKinds(home), expected);
    QVERIFY(!home.worldCountries()->index(0).data(lmp::ui::CountryCardModel::ArtistsRole).toString().isEmpty());
    QCOMPARE(home.worldCountries()->index(0).data(lmp::ui::CountryCardModel::ArtworkUrlRole).toUrl(),
             QUrl(QStringLiteral("image://placeholder/countries/br")));

    home.openMood(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("served-mood:feel-good"));
    home.openGenre(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("served-mood:pop"));
    home.openDecade(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("served-decade:1980"));

    lmp::core::home::ServedWorld servedWorld(parts.catalog);
    lmp::ui::WorldPagesViewModel world({.lists = parts.world.lists,
                                        .actions = *m_actions,
                                        .player = *m_controller,
                                        .trackMenu = *m_menu,
                                        .navigator = *m_navigator,
                                        .servedLists = [&home] { return home.servedLists(); },
                                        .servedWorld = &servedWorld});
    // Home has only some of the countries; the page waits for all of them.
    home.seeAll(lmp::ui::WorldHome::Countries);
    QCOMPARE(world.countries()->count(), 0);
    QVERIFY(world.loading());
    QVERIFY(m_modes->session.transport.answer(
        QStringLiteral("/v1/music/catalog/world"),
        FakeHttpTransport::ok(R"({"items":[{"country":"jp","artists":)" + singer + R"(},{"country":"br","artists":)"
                              + singer + "}]}")));
    QTRY_COMPARE(world.countries()->count(), 2);
    QVERIFY(!world.loading());
    QCOMPARE(world.countries()->codeAt(0), QStringLiteral("br"));

    // A country's page is the server's too.
    world.openCountry(0);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Country);
    QVERIFY(m_modes->session.transport.answer(
        QStringLiteral("/v1/music/catalog/world/br"),
        FakeHttpTransport::ok(R"({"popularArtistsShelf":{"items":)" + singer + R"(},"topSongsShelf":)"
                              + servedShelf("top-songs", {}, "song", {songItem("one"), songItem("two")}) + "}")));
    QTRY_COMPARE(world.topSongs()->count(), 2);
    QCOMPARE(world.popularArtists()->count(), 1);
    QVERIFY(world.error().isEmpty());
}

void HomeViewModelTest::homeEndsWithTheLibrary()
{
    addSong(QStringLiteral("One"), QStringLiteral("Night Owls"), QStringLiteral("Rock"));
    WorldParts parts(m_player->settings);
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Addons));
    HomeViewModel home({.library = *m_queries,
                        .actions = *m_actions,
                        .collections = *m_collectionActions,
                        .player = *m_controller,
                        .scanner = *m_scanner,
                        .mixes = *m_mixes,
                        .trackMenu = *m_menu,
                        .navigator = *m_navigator,
                        .now = [this] { return m_now; },
                        .mode = &m_modes->modes,
                        .dailyLists = &parts.lists,
                        .homeCountry = &parts.country,
                        .similarSongs = &parts.similar});
    home.open();
    lmp::core::melometa::DailyLists lists = lmp::core::melometa::DailyLists::named();
    lists.newReleases.items = {albumCard(QStringLiteral("One"))};
    lists.popularAlbums.items = {albumCard(QStringLiteral("Two"))};
    parts.lists.answer(lists);
    QTRY_VERIFY(!home.worldLoading());
    QCOMPARE(tiersOf(home), (QStringList{QStringLiteral("For you: Your mixes"), QStringLiteral("New and trending: New Albums"),
                                         QStringLiteral("Explore: Top charts"),
                                         QStringLiteral("From your library: Recently Added")}));
}

QTEST_MAIN(HomeViewModelTest)
#include "tst_home_view_model.moc"
