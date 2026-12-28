#include <QDateTime>
#include <QObject>
#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "AddonsFixture.h"
#include "TempLibrary.h"
#include "core/db/SavedStationRepository.h"
#include "core/db/TrackRepository.h"
#include "core/library/UserDataOperationGate.h"
#include "core/model/CatalogSourceKey.h"
#include "core/stations/SavedStations.h"

using lmp::core::Track;
using lmp::core::addon::AddonSongKind;
using lmp::core::db::SavedStationRepository;
using lmp::core::db::TrackRepository;
using lmp::core::stations::SavedStations;
using lmp::test::AddonsFixture;

namespace {

const QString kDirectoryId = QStringLiteral("960cf833-0601-11e8-ae97-52543be04c81");

[[nodiscard]] Track stationOf(const QString& addonId, const QString& id, const QString& name)
{
    Track station = AddonsFixture::addonSong(addonId, id, AddonSongKind::Station);
    station.title = name;
    return station;
}

} // namespace

// The radio stations the listener keeps: which one is which, their order, and
// that they are no part of the library.
class SavedStationsTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void stationsKeepTheirPlace();
    void anotherSourcesCopyIsTheSameStation();
    void aSongIsNoStation();
    void aStationKeepsItsDetails();
    void nothingChangesDuringACleanUp();
    void cleaningUpForgetsThem();
    void likedStationsMoveOver();

private:
    [[nodiscard]] QStringList names() const;
    void like(const Track& track);

    QDateTime m_now;
    std::unique_ptr<TempLibrary> m_library;
    std::unique_ptr<TrackRepository> m_tracks;
    std::unique_ptr<SavedStationRepository> m_rows;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<SavedStations> m_saved;
};

void SavedStationsTest::init()
{
    m_saved.reset();
    m_rows.reset();
    m_tracks.reset();
    m_library = std::make_unique<TempLibrary>();
    QVERIFY(m_library->ok());
    m_tracks = std::make_unique<TrackRepository>(m_library->database());
    m_rows = std::make_unique<SavedStationRepository>(m_library->database());
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_now = QDateTime::fromSecsSinceEpoch(1'800'000'000);
    m_saved = std::make_unique<SavedStations>(*m_rows, *m_gate, [this] { return m_now = m_now.addSecs(1); });
}

QStringList SavedStationsTest::names() const
{
    QStringList names;
    for (const Track& station : m_saved->stations()) {
        names.append(station.title);
    }
    return names;
}

void SavedStationsTest::like(const Track& track)
{
    const QString key = lmp::core::catalogSourceKey(track);
    QVERIFY(m_tracks->upsertRemoteTrack(track, key).isOk());
    QVERIFY(m_tracks->setLiked(key, true).isOk());
}

void SavedStationsTest::stationsKeepTheirPlace()
{
    QSignalSpy changes(m_saved.get(), &SavedStations::changed);
    const Track one = stationOf(QStringLiteral("a"), QStringLiteral("1"), QStringLiteral("One"));
    const Track two = stationOf(QStringLiteral("a"), QStringLiteral("2"), QStringLiteral("Two"));
    QCOMPARE(m_saved->toggle(one), std::optional(true));
    QCOMPARE(m_saved->toggle(two), std::optional(true));
    QCOMPARE(names(), QStringList({QStringLiteral("One"), QStringLiteral("Two")}));
    QVERIFY(m_saved->lookup()(one));

    QCOMPARE(m_saved->toggle(two), std::optional(false));
    QCOMPARE(names(), QStringList({QStringLiteral("One")}));
    QVERIFY(!m_saved->lookup()(two));
    QCOMPARE(changes.count(), 3);
}

void SavedStationsTest::anotherSourcesCopyIsTheSameStation()
{
    const Track fromAddon =
        stationOf(QStringLiteral("a"), QStringLiteral("st-") + kDirectoryId, QStringLiteral("From an addon"));
    const Track fromRadiometa = stationOf(QStringLiteral("radiometa"), kDirectoryId, QStringLiteral("From Radiometa"));
    QCOMPARE(m_saved->toggle(fromAddon), std::optional(true));
    QVERIFY(m_saved->lookup()(fromRadiometa));
    QCOMPARE(m_saved->toggle(fromRadiometa), std::optional(false));
    QVERIFY(names().isEmpty());
}

void SavedStationsTest::aSongIsNoStation()
{
    QCOMPARE(m_saved->toggle(AddonsFixture::addonSong(QStringLiteral("a"), QStringLiteral("1"))), std::nullopt);
    QVERIFY(names().isEmpty());
}

void SavedStationsTest::aStationKeepsItsDetails()
{
    Track station = stationOf(QStringLiteral("a"), QStringLiteral("1"), QStringLiteral("One"));
    station.artist = QStringLiteral("India");
    station.artworkUrl = QStringLiteral("https://pictures.example.test/one.png");
    station.genre = QStringLiteral("jazz");
    QCOMPARE(m_saved->toggle(station), std::optional(true));

    const Track saved = m_saved->stations().first();
    QCOMPARE(saved.sourceUrl, station.sourceUrl);
    QCOMPARE(saved.artist, station.artist);
    QCOMPARE(saved.artworkUrl, station.artworkUrl);
    QCOMPARE(saved.genre, station.genre);
    QCOMPARE(lmp::core::catalogSourceKey(saved), lmp::core::catalogSourceKey(station));
    QVERIFY(saved.liked);
}

void SavedStationsTest::nothingChangesDuringACleanUp()
{
    QVERIFY(m_gate->closeAdmissions());
    QCOMPARE(m_saved->toggle(stationOf(QStringLiteral("a"), QStringLiteral("1"), QStringLiteral("One"))), std::nullopt);
    m_gate->reopen();
    QVERIFY(names().isEmpty());
}

void SavedStationsTest::cleaningUpForgetsThem()
{
    QCOMPARE(m_saved->toggle(stationOf(QStringLiteral("a"), QStringLiteral("1"), QStringLiteral("One"))),
             std::optional(true));
    QVERIFY(m_tracks->clearAllUserData().isOk());
    QVERIFY(names().isEmpty());
}

void SavedStationsTest::likedStationsMoveOver()
{
    const Track song = AddonsFixture::addonSong(QStringLiteral("a"), QStringLiteral("song"));
    const Track saved = stationOf(QStringLiteral("a"), QStringLiteral("1"), QStringLiteral("Saved"));
    like(song);
    like(stationOf(QStringLiteral("a"), QStringLiteral("2"), QStringLiteral("Liked first")));
    like(stationOf(QStringLiteral("a"), QStringLiteral("3"), QStringLiteral("Liked last")));
    like(saved);
    QCOMPARE(m_saved->toggle(saved), std::optional(true));

    m_saved->adoptLikedStations();
    QCOMPARE(names(), QStringList({QStringLiteral("Saved"), QStringLiteral("Liked first"), QStringLiteral("Liked last")}));
    QCOMPARE(m_library->number("SELECT COUNT(*) FROM Tracks WHERE IsLiked=1;"), 1);

    // Taken out since, they do not come back.
    QCOMPARE(m_saved->toggle(saved), std::optional(false));
    m_saved->adoptLikedStations();
    QCOMPARE(names().size(), 2);
}

QTEST_GUILESS_MAIN(SavedStationsTest)
#include "tst_saved_stations.moc"
