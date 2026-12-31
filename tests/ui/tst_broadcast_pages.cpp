#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "../core/AddonsFixture.h"
#include "../core/FakeConnectSocket.h"
#include "../core/InlineDatabaseReadRunner.h"
#include "../core/PlayerFixture.h"
#include "core/addon/AddonBroadcasts.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/connect/ConnectSync.h"
#include "core/connect/ConnectTracks.h"
#include "core/db/CollectionRepository.h"
#include "core/db/DatabaseReader.h"
#include "core/db/GroupQueries.h"
#include "core/db/TrackRepository.h"
#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/radiometa/BroadcastsWithRadiometa.h"
#include "core/stations/SavedStations.h"
#include "ui/broadcasts/LiveRadioViewModel.h"
#include "ui/broadcasts/StationsViewModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/player/PlayerBarViewModel.h"
#include "ui/tracks/TrackMenuBuilder.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::core::Track;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddonSongKind;
using lmp::test::AddonsFixture;
using lmp::test::FakeHttpTransport;
using lmp::ui::Route;
using lmp::ui::StationsViewModel;

namespace {

const QString kPodcasts = QStringLiteral("/v1/podcasts");
const QString kStations = QStringLiteral("/v1/stations");

FakeHttpTransport::Outcome podcasts(const QByteArray& id, const QByteArray& title)
{
    return FakeHttpTransport::ok(R"({"podcasts":[{"id":")" + id + R"(","title":")" + title + R"(","author":"Someone"}]})");
}

FakeHttpTransport::Outcome stations(const QByteArray& entries)
{
    return FakeHttpTransport::ok(R"({"stations":[)" + entries + "]}");
}

QByteArray numbered(int count)
{
    QByteArrayList entries;
    for (int number = 0; number < count; ++number) {
        const QByteArray id = QByteArray::number(number);
        entries.append(R"({"id":"st-)" + id + R"(","name":"FM )" + id + R"("})");
    }
    return entries.join(',');
}

// Six stations with rock and five with jazz.
QByteArray mixed()
{
    QByteArrayList entries;
    for (int number = 0; number < 11; ++number) {
        const QByteArray id = QByteArray::number(number);
        entries.append(R"({"id":"st-)" + id + R"(","name":"FM )" + id + R"(","tags":[")" + (number < 6 ? "rock" : "jazz") + R"("]})");
    }
    return entries.join(',');
}

} // namespace

// The Live radio page and the addons' broadcasts, on a fake network.
class BroadcastPagesTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void popularPodcastsComeFromTheFirstAddonWithAny();
    void stationsOfACountryThenByName();
    void radiometaComesAfterTheAddons();
    void theDialSortsACountrysStations();
    void moreStationsFollowTheFirstOnes();
    void theDialPlaysAndPauses();
    void savedStationsComeFirstOnTheDial();
    void theSavedStationsOpenFromElsewhere();
    void aSavedStationIsKnownInEveryList();
    void aSavedStationWithoutItsAddonSaysSo();
    void aStationOnAnotherDeviceHasThoseItWasStartedAmong();
    void aPlayingStationHasOthersBesideIt();
    void anOlderAnswerIsDropped();
    void playedStationsComeBack();
    void menusOfferOnlyWhatFits();

private:
    [[nodiscard]] FakeHttpTransport& transport() { return m_addons->transport(); }
    void open(Route::Kind kind) { m_navigator->push(Route(kind)); }
    [[nodiscard]] QStringList foundTitles() const;
    // As a song that was listened to and stopped at `seconds`.
    void keepAsPlayed(const Track& track, quint64 order, double seconds);
    [[nodiscard]] QStringList menuOf(const Track& track);

    std::unique_ptr<AddonsFixture> m_addons;
    std::unique_ptr<PlayerFixture> m_playback;
    std::unique_ptr<lmp::core::PlayerController> m_player;
    std::unique_ptr<lmp::core::db::DatabaseReader> m_reader;
    std::unique_ptr<lmp::core::db::TrackRepository> m_tracks;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::db::SavedStationRepository> m_savedRows;
    std::unique_ptr<lmp::core::stations::SavedStations> m_saved;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::ui::TrackMenuController> m_menu;
    std::unique_ptr<lmp::ui::Navigator> m_navigator;
    std::unique_ptr<lmp::core::addon::AddonBroadcasts> m_broadcasts;
    std::unique_ptr<lmp::core::radiometa::BroadcastsWithRadiometa> m_withRadiometa;
    lmp::core::catalog::BroadcastSource::Stations m_radiometaAnswer{QList<Track>()};
    std::unique_ptr<StationsViewModel> m_stations;
    QString m_first;
    QString m_second;
};

void BroadcastPagesTest::init()
{
    const lmp::core::addon::AddonAbilities both = AddonAbility::Podcasts | AddonAbility::Stations;
    m_addons = std::make_unique<AddonsFixture>();
    m_first = m_addons->add(QStringLiteral("one.example.test"), both);
    m_second = m_addons->add(QStringLiteral("two.example.test"), both);
    m_addons->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | both);

    m_playback = std::make_unique<PlayerFixture>();
    lmp::core::db::Database& database = m_addons->library.database();
    m_player = m_playback->makeController();
    m_reader = std::make_unique<lmp::core::db::DatabaseReader>(
        std::make_unique<lmp::test::InlineDatabaseReadRunner>(database));
    m_tracks = std::make_unique<lmp::core::db::TrackRepository>(database);
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_savedRows = std::make_unique<lmp::core::db::SavedStationRepository>(database);
    m_saved = std::make_unique<lmp::core::stations::SavedStations>(*m_savedRows, *m_gate);
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_player, *m_tracks, *m_collections, *m_groups, m_addons->modes, *m_gate, nullptr, m_saved.get()});
    m_menu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_navigator = std::make_unique<lmp::ui::Navigator>();
    m_broadcasts = std::make_unique<lmp::core::addon::AddonBroadcasts>(lmp::core::addon::AddonBroadcasts::Dependencies{
        .addons = m_addons->addons, .client = m_addons->addonClient});
    m_addons->modes.setRadiometaEnabled(false);
    m_withRadiometa = std::make_unique<lmp::core::radiometa::BroadcastsWithRadiometa>(
        lmp::core::radiometa::BroadcastsWithRadiometa::Dependencies{
            .sourceInUse = [this]() -> lmp::core::catalog::BroadcastSource& { return *m_broadcasts; },
            .radiometa = [this](const QString&,
                                const QString&) { return QtFuture::makeReadyValueFuture(m_radiometaAnswer); },
            .mode = m_addons->modes});

    m_stations = std::make_unique<StationsViewModel>(StationsViewModel::Parts{
        *m_withRadiometa, *m_reader, *m_actions, *m_player, *m_menu, *m_navigator,
        [] { return QStringLiteral("in"); }});
}

void BroadcastPagesTest::cleanup()
{
    m_stations.reset();
    m_withRadiometa.reset();
    m_broadcasts.reset();
    m_navigator.reset();
    m_menu.reset();
    m_actions.reset();
    m_saved.reset();
    m_savedRows.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_tracks.reset();
    m_reader.reset();
    m_player.reset();
    m_playback.reset();
    m_addons.reset();
}

void BroadcastPagesTest::keepAsPlayed(const Track& track, quint64 order, double seconds)
{
    const QString key = lmp::core::catalogSourceKey(track);
    QVERIFY(m_tracks->upsertRemoteTrack(track, key).isOk());
    QVERIFY(m_tracks->recordPlayback(key, order).isOk());
    QVERIFY(m_tracks->recordPlaybackPosition(key, seconds).isOk());
}

QStringList BroadcastPagesTest::foundTitles() const
{
    QStringList titles;
    for (const Track& station : m_stations->found()->tracks()) {
        titles.append(station.title);
    }
    return titles;
}

QStringList BroadcastPagesTest::menuOf(const Track& track)
{
    m_menu->prepare(track, {track});
    QStringList ids;
    const lmp::ui::MenuItemListModel& items = *m_menu->menu();
    for (int row = 0; row < items.rowCount(); ++row) {
        ids.append(items.data(items.index(row), lmp::ui::MenuItemListModel::ItemIdRole).toString());
    }
    return ids;
}

void BroadcastPagesTest::popularPodcastsComeFromTheFirstAddonWithAny()
{
    transport().script(kPodcasts, FakeHttpTransport::ok(R"({"podcasts":[]})"));
    transport().script(kPodcasts, podcasts("p1", "Daily Talk"));
    const auto answer = m_broadcasts->popularPodcasts(QStringLiteral("in"), {});
    QTRY_VERIFY(answer.isFinished());
    QVERIFY(answer.result().isOk());
    QCOMPARE(answer.result().value().podcasts.size(), 1);
    QVERIFY(answer.result().value().topics.isEmpty());
    QCOMPARE(m_addons->hostsAsked(kPodcasts), QStringList({QStringLiteral("one.example.test"), QStringLiteral("two.example.test")}));
    QCOMPARE(m_addons->lastQuery(), QByteArray("country=in"));
}

void BroadcastPagesTest::stationsOfACountryThenByName()
{
    transport().script(kStations, stations(R"({"id":"st-1","name":"Radio One","country":"IN"})"));
    open(Route::Kind::Stations);
    QTRY_COMPARE(m_stations->found()->count(), 1);
    QCOMPARE(m_addons->lastQuery(), QByteArray("country=in"));
    QCOMPARE(m_stations->countryName(), QStringLiteral("India"));
    // A country is written as its name.
    QCOMPARE(m_stations->found()->trackAt(0).artist, QStringLiteral("India"));

    // A name is looked for everywhere.
    transport().script(kStations, stations(R"({"id":"st-2","name":"Jazz FM","country":"GB"})"));
    m_stations->find(QStringLiteral(" jazz "));
    QTRY_COMPARE(m_stations->found()->count(), 1);
    QCOMPARE(m_addons->lastQuery(), QByteArray("q=jazz"));

    transport().script(kStations, stations({}));
    transport().script(kStations, stations({}));
    m_stations->find(QStringLiteral("zzz"));
    QTRY_VERIFY(!m_stations->error().isEmpty());
    QCOMPARE(m_stations->found()->count(), 0);

    // Another country ends the search.
    m_stations->setCountrySearch(QStringLiteral("germ"));
    QCOMPARE(m_stations->countryChoices().size(), 1);
    transport().script(kStations, stations(R"({"id":"st-3","name":"Radio Drei","tags":["pop"]})"));
    m_stations->chooseCountry(m_stations->countryChoices().first().toMap().value(QStringLiteral("code")).toString());
    QTRY_COMPARE(m_stations->found()->count(), 1);
    QVERIFY(m_stations->name().isEmpty());
    QCOMPARE(m_addons->lastQuery(), QByteArray("country=de"));

    m_stations->play(m_stations->found(), 0);
    settle();
    QCOMPARE(m_player->currentTrack()->title, QStringLiteral("Radio Drei"));
}

void BroadcastPagesTest::radiometaComesAfterTheAddons()
{
    Track own;
    own.title = QStringLiteral("Radiometa's");
    own.sourceKind = QStringLiteral("remote");
    own.sourceUrl = QStringLiteral("https://radiometa.addon.invalid/stations/960cf833-0601-11e8-ae97-52543be04c81");
    m_radiometaAnswer = QList<Track>{own};
    const auto nothing = FakeHttpTransport::ok(R"({"stations":[]})");

    // Switched off, it is not asked.
    transport().script(kStations, nothing);
    transport().script(kStations, nothing);
    open(Route::Kind::Stations);
    QTRY_VERIFY(!m_stations->error().isEmpty());
    QCOMPARE(m_stations->found()->count(), 0);

    m_addons->modes.setRadiometaEnabled(true);
    transport().script(kStations, nothing);
    transport().script(kStations, nothing);
    m_stations->followSource();
    QTRY_COMPARE(m_stations->found()->count(), 1);
    QCOMPARE(m_stations->found()->trackAt(0).title, own.title);

    // An addon with stations answers alone, and the old ones leave at once.
    m_stations->followSource();
    QCOMPARE(m_stations->found()->count(), 0);
    QVERIFY(transport().answer(kStations, stations(R"({"id":"st-1","name":"An addon FM"})")));
    QTRY_COMPARE(m_stations->found()->count(), 1);
    QCOMPARE(m_stations->found()->trackAt(0).title, QStringLiteral("An addon FM"));
}

void BroadcastPagesTest::theDialSortsACountrysStations()
{
    transport().script(kStations, stations(mixed()));
    open(Route::Kind::Stations);
    QTRY_COMPARE(m_stations->stops()->count(), 3);
    QCOMPARE(m_stations->tuned(), 0);
    QCOMPARE(m_stations->found()->count(), 11);

    QSignalSpy retuned(m_stations.get(), &StationsViewModel::tunedStationsChanged);
    m_stations->tune(1);
    QCOMPARE(retuned.count(), 1);
    QCOMPARE(m_stations->tuned(), 1);
    QCOMPARE(m_stations->found()->count(), 6);
    // Only full rows.
    m_stations->setColumns(4);
    QCOMPARE(m_stations->found()->count(), 4);
    m_stations->tune(7);
    QCOMPARE(m_stations->tuned(), 1);

    // A search shows all it finds, and leaves the dial where it is.
    transport().script(kStations, stations(mixed()));
    m_stations->find(QStringLiteral("fm"));
    QTRY_COMPARE(m_stations->found()->count(), 11);
    QCOMPARE(m_stations->stops()->count(), 3);
    m_stations->find({});
    QCOMPARE(m_stations->found()->count(), 4);
    QCOMPARE(m_stations->tuned(), 1);

    // Another country starts at its popular stations.
    m_stations->chooseCountry(QStringLiteral("de"));
    QCOMPARE(m_stations->tuned(), 0);
    QCOMPARE(m_stations->stops()->count(), 1);
    QCOMPARE(m_stations->found()->count(), 0);
}

void BroadcastPagesTest::moreStationsFollowTheFirstOnes()
{
    transport().script(kStations, stations(numbered(150)));
    open(Route::Kind::Stations);
    m_stations->setColumns(7);
    QTRY_COMPARE(m_stations->found()->count(), 56);

    // Those on screen stay as they are.
    const QStringList first = foundTitles();
    QSignalSpy redrawn(m_stations->found(), &QAbstractItemModel::modelReset);
    m_stations->showMore();
    QCOMPARE(m_stations->found()->count(), 119);
    QCOMPARE(foundTitles().first(first.size()), first);
    QCOMPARE(redrawn.count(), 0);

    // Up to the last full row.
    m_stations->showMore();
    QCOMPARE(m_stations->found()->count(), 147);
    m_stations->showMore();
    QCOMPARE(m_stations->found()->count(), 147);

    // Asked again, the page keeps what it showed.
    transport().script(kStations, stations(numbered(150)));
    m_stations->refresh();
    settle();
    QCOMPARE(m_stations->found()->count(), 147);

    // Another country starts small.
    transport().script(kStations, stations(numbered(150)));
    m_stations->chooseCountry(QStringLiteral("de"));
    QTRY_COMPARE(m_stations->found()->count(), 56);
}

void BroadcastPagesTest::theDialPlaysAndPauses()
{
    transport().script(kStations, stations(mixed()));
    open(Route::Kind::Stations);
    QTRY_COMPARE(m_stations->stops()->count(), 3);
    m_stations->tune(1);
    QVERIFY(!m_stations->onAir());

    m_stations->toggleTuned();
    settle();
    QCOMPARE(m_player->currentTrack()->title, m_stations->found()->trackAt(0).title);
    // Already while it connects.
    QVERIFY(m_stations->onAir());
    m_playback->audio.start();
    QVERIFY(m_stations->onAir());

    m_stations->toggleTuned();
    m_playback->audio.paused();
    QVERIFY(!m_stations->onAir());
    m_stations->toggleTuned();
    m_playback->audio.start();
    QVERIFY(m_stations->onAir());

    // The other sound's stations do not play.
    m_stations->tune(2);
    QVERIFY(!m_stations->onAir());
    // The popular ones hold all of them here.
    m_stations->tune(0);
    QVERIFY(m_stations->onAir());
}

void BroadcastPagesTest::anOlderAnswerIsDropped()
{
    open(Route::Kind::Stations);
    m_stations->find(QStringLiteral("jazz"));
    QCOMPARE(transport().requestCount(kStations), 2);
    QVERIFY(transport().answer(kStations, stations(R"({"id":"st-1","name":"Radio One"})")));
    settle();
    QCOMPARE(m_stations->found()->count(), 0);
    QVERIFY(transport().answer(kStations, stations(R"({"id":"st-2","name":"Jazz FM"})")));
    QTRY_COMPARE(m_stations->found()->count(), 1);
    QCOMPARE(m_stations->found()->trackAt(0).title, QStringLiteral("Jazz FM"));
}

void BroadcastPagesTest::playedStationsComeBack()
{
    keepAsPlayed(AddonsFixture::addonSong(m_first, QStringLiteral("st-1"), AddonSongKind::Station), 1, 0.0);
    keepAsPlayed(AddonsFixture::addonSong(m_first, QStringLiteral("s1")), 2, 0.0);
    open(Route::Kind::Stations);
    QTRY_COMPARE(m_stations->recent()->count(), 1);
}

void BroadcastPagesTest::savedStationsComeFirstOnTheDial()
{
    transport().script(kStations, stations(mixed()));
    open(Route::Kind::Stations);
    QTRY_COMPARE(m_stations->stops()->count(), 3);

    // The first one adds the stop, and the dial stays on the popular ones.
    m_stations->toggleSaved(1);
    QCOMPARE(m_stations->stops()->count(), 4);
    QCOMPARE(m_stations->tuned(), 1);
    QCOMPARE(m_stations->found()->count(), 11);
    m_stations->toggleSaved(3);

    // All of them, however many fit in a row.
    m_stations->setColumns(5);
    m_stations->tune(0);
    QCOMPARE(foundTitles().size(), 2);
    const lmp::ui::StationStopModel& stops = *m_stations->stops();
    QCOMPARE(stops.data(stops.index(0), lmp::ui::StationStopModel::NameRole).toString(), QStringLiteral("Your stations"));

    // Another country starts at its popular stations and keeps the saved ones.
    transport().script(kStations, stations(mixed()));
    m_stations->chooseCountry(QStringLiteral("de"));
    QTRY_COMPARE(m_stations->stops()->count(), 4);
    QCOMPARE(m_stations->tuned(), 1);

    // Without any the stop is gone.
    m_stations->tune(0);
    m_stations->toggleSaved(0);
    m_stations->toggleSaved(0);
    QCOMPARE(m_stations->stops()->count(), 3);
    QCOMPARE(m_stations->tuned(), 0);
    QCOMPARE(m_stations->found()->count(), 10);
}

void BroadcastPagesTest::theSavedStationsOpenFromElsewhere()
{
    // With none saved the page opens as it was.
    transport().script(kStations, stations(mixed()));
    open(Route::Kind::Settings);
    QVERIFY(m_stations->openSaved());
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Stations);
    QTRY_COMPARE(m_stations->stops()->count(), 3);
    QVERIFY(!m_stations->openSaved());

    m_stations->toggleSaved(1);
    QCOMPARE(m_stations->tuned(), 1);
    transport().script(kStations, stations(mixed()));
    open(Route::Kind::Settings);
    QVERIFY(m_stations->openSaved());
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Stations);
    QCOMPARE(m_stations->tuned(), 0);
    QCOMPARE(m_stations->found()->count(), 1);

    // On the page itself: from another stop, and from a search. Then nothing is left to do.
    m_stations->tune(2);
    QVERIFY(m_stations->openSaved());
    QCOMPARE(m_stations->tuned(), 0);
    m_stations->find(QStringLiteral("jazz"));
    QVERIFY(m_stations->openSaved());
    QVERIFY(m_stations->name().isEmpty());
    QCOMPARE(m_stations->found()->count(), 1);
    const qsizetype depth = m_navigator->depth();
    QVERIFY(!m_stations->openSaved());
    QCOMPARE(m_navigator->depth(), depth);
}

void BroadcastPagesTest::aSavedStationIsKnownInEveryList()
{
    const Track played = AddonsFixture::addonSong(m_first, QStringLiteral("st-1"), AddonSongKind::Station);
    keepAsPlayed(played, 1, 0);
    transport().script(kStations, stations(mixed()));
    open(Route::Kind::Stations);
    QTRY_COMPARE(m_stations->stops()->count(), 3);
    QTRY_COMPARE(m_stations->recent()->count(), 1);
    QVERIFY(!m_stations->recent()->trackAt(0).liked);

    QCOMPARE(m_actions->toggleLike(played), std::optional(true));
    QVERIFY(m_stations->recent()->trackAt(0).liked);
    int saved = 0;
    for (const Track& station : m_stations->found()->tracks()) {
        saved += station.liked ? 1 : 0;
    }
    QCOMPARE(saved, 1);
    QCOMPARE(m_addons->library.number("SELECT COUNT(*) FROM Tracks WHERE IsLiked=1;"), 0);
}

void BroadcastPagesTest::aSavedStationWithoutItsAddonSaysSo()
{
    QCOMPARE(m_saved->toggle(AddonsFixture::addonSong(m_first, QStringLiteral("st-1"), AddonSongKind::Station)),
             std::optional(true));
    QVERIFY(!m_actions->savedStations().first().unavailable);
    m_addons->modes.setAddonAbilities({});
    QVERIFY(m_actions->savedStations().first().unavailable);
    QVERIFY(!m_actions->savedStations().first().unavailableReason.isEmpty());
}

void BroadcastPagesTest::aStationOnAnotherDeviceHasThoseItWasStartedAmong()
{
    ConnectHarness harness(m_playback->clock);
    lmp::core::connect::ConnectSync sync(
        {.client = *harness.client, .player = *m_player, .clock = m_playback->clock, .castDeviceName = {}});
    lmp::ui::PlayerBarViewModel bar(*m_player, &sync, m_actions.get());
    lmp::ui::LiveRadioViewModel beside(bar, *m_player, *m_actions, *m_menu, [](const QString&) {});
    harness.client->start();
    settle();
    harness.socket().serverOpen();

    const auto station = [](int number) {
        return QJsonObject{{"id", QStringLiteral("station:11111111-2222-4333-8444-55555555555%1").arg(number)},
                           {"title", QStringLiteral("Station %1").arg(number)},
                           {"genre", "jazz"}};
    };
    const auto session = [](const QJsonObject& state) {
        return QJsonObject{{"activeDeviceId", "phone-0001"}, {"state", state}};
    };
    QJsonObject state{{"track", station(2)},
                      {"playing", true},
                      {"volume", 40},
                      {"previous", QJsonArray{station(1)}},
                      {"upcoming", QJsonArray{station(3)}}};
    harness.socket().serverSend(
        {{"type", "welcome"},
         {"epoch", 2},
         {"devices", QJsonArray{QJsonObject{{"deviceId", "phone-0001"}, {"name", "Phone"}, {"kind", "android"}}}},
         {"session", session(state)}});
    QVERIFY(bar.live());
    QCOMPARE(beside.stations()->count(), 3);
    QCOMPARE(beside.stations()->trackAt(0).title, QStringLiteral("Station 1"));

    // The same station reported again draws nothing anew.
    QSignalSpy changes(&beside, &lmp::ui::LiveRadioViewModel::changed);
    QSignalSpy resets(beside.stations(), &QAbstractItemModel::modelReset);
    state.insert("volume", 55);
    harness.socket().serverSend({{"type", "session"}, {"session", session(state)}});
    QCOMPARE(bar.volume(), 55);
    QCOMPARE(changes.count(), 0);
    QCOMPARE(resets.count(), 0);
}

void BroadcastPagesTest::aPlayingStationHasOthersBesideIt()
{
    lmp::ui::PlayerBarViewModel bar(*m_player, nullptr, m_actions.get());
    QString searched;
    lmp::ui::LiveRadioViewModel beside(bar, *m_player, *m_actions, *m_menu,
                                       [&searched](const QString& words) { searched = words; });
    lmp::ui::TrackListModel& offered = *beside.stations();
    const auto isPlaying = [&offered](int row) {
        return offered.data(offered.index(row), lmp::ui::TrackListModel::PlayingRole).toBool();
    };
    QCOMPARE(offered.count(), 0);

    // With none saved: those it was started among.
    transport().script(kStations, stations(mixed()));
    open(Route::Kind::Stations);
    QTRY_COMPARE(m_stations->stops()->count(), 3);
    m_stations->play(m_stations->found(), 2);
    settle();
    QVERIFY(bar.live());
    QCOMPARE(beside.title(), QStringLiteral("More stations"));
    QCOMPARE(offered.count(), 11);
    QVERIFY(isPlaying(2));
    QCOMPARE(bar.likeText(), QStringLiteral("Save to your stations"));

    // The song on air, for as long as the station is.
    m_playback->audio.broadcastTitle(QStringLiteral("Unknown - Neel Gagan"));
    QCOMPARE(beside.song(), QStringLiteral("Neel Gagan"));
    beside.findSong();
    QCOMPARE(searched, QStringLiteral("Neel Gagan"));

    // The heart of the player saves it, and only the saved ones show from then on.
    bar.toggleLike();
    QVERIFY(bar.liked());
    QCOMPARE(bar.likeText(), QStringLiteral("Remove from your stations"));
    QCOMPARE(beside.title(), QStringLiteral("Your stations"));
    QCOMPARE(offered.count(), 1);
    QVERIFY(isPlaying(0));

    m_stations->toggleSaved(5);
    QCOMPARE(offered.count(), 2);
    beside.play(1);
    settle();
    QVERIFY(isPlaying(1));
    QCOMPARE(m_player->currentTrack()->title, offered.trackAt(1).title);
    QCOMPARE(beside.song(), QString());
}

void BroadcastPagesTest::menusOfferOnlyWhatFits()
{
    using lmp::ui::TrackMenuBuilder;
    m_addons->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | AddonAbility::Radio | AddonAbility::Pages | AddonAbility::Podcasts);
    Track song = AddonsFixture::addonSong(m_first, QStringLiteral("s1"));
    const QStringList songMenu = menuOf(song);
    QVERIFY(songMenu.contains(QString(TrackMenuBuilder::Mix)));
    QVERIFY(songMenu.contains(QString(TrackMenuBuilder::Artist)));

    // Also not once it is in the library.
    Track station = AddonsFixture::addonSong(m_first, QStringLiteral("st-1"), AddonSongKind::Station);
    station.rowId = 7;
    const QStringList stationMenu = menuOf(station);
    QVERIFY(stationMenu.contains(QString(TrackMenuBuilder::Like)));
    for (const QLatin1StringView item : {TrackMenuBuilder::Mix, TrackMenuBuilder::Artist, TrackMenuBuilder::Album}) {
        QVERIFY2(!stationMenu.contains(QString(item)), item.data());
    }

    Track episode = AddonsFixture::addonSong(m_first, QStringLiteral("e1"), AddonSongKind::Episode);
    episode.album = QStringLiteral("Daily Talk");
    episode.albumCatalogId = QStringLiteral("p1");
    const QStringList episodeMenu = menuOf(episode);
    QVERIFY(episodeMenu.contains(QString(TrackMenuBuilder::Album)));
    QVERIFY(!episodeMenu.contains(QString(TrackMenuBuilder::Mix)));
    QVERIFY(!episodeMenu.contains(QString(TrackMenuBuilder::Artist)));
}

QTEST_GUILESS_MAIN(BroadcastPagesTest)
#include "tst_broadcast_pages.moc"
