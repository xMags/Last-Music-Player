#include <QDateTime>
#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>

#include "DailyListsFixture.h"
#include "core/melometa/DailyLists.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::melometa::DailyLists;
using lmp::core::melometa::DailyListsStore;
using lmp::core::melometa::parseDailyLists;

namespace {

void writeFile(const QString& path, const QByteArray& content, const QDateTime& modified)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(content), content.size());
    QVERIFY(file.flush());
    QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
}

} // namespace

// The day's lists Melometa shows on Home.
class DailyListsTest : public QObject {
    Q_OBJECT

private slots:
    void readsEveryList();
    void leavesOutUnusableEntries();
    void refusesAnythingElse_data();
    void refusesAnythingElse();
    void findsAShelfByItsId();
    void readsAReplacedFileAndSurvivesABrokenOne();
    void aCountrysListsReplaceTheWorlds();
};

void DailyListsTest::readsEveryList()
{
    const Result<DailyLists> lists = parseDailyLists(lmp::test::dailyListsJson());
    QVERIFY(lists);

    const DailyLists& found = lists.value();
    QCOMPARE(found.newReleases.items.size(), 1);
    QCOMPARE(found.newReleases.items.first().title, QStringLiteral("Night Album"));
    QVERIFY(found.newReleases.items.first().releaseKind == lmp::core::catalog::ReleaseKind::Ep);
    QCOMPARE(found.popularArtists.items.first().title, QStringLiteral("Mira Sol"));
    QCOMPARE(found.topSongs.items.size(), 6);
    QCOMPARE(found.topSongs.items.first().track->artist, QStringLiteral("Mira Sol"));
    QCOMPARE(found.genres.size(), 1);
    QCOMPARE(found.genres.first().title, QStringLiteral("Hip-hop"));
    // Only real codes: they become file names.
    QCOMPARE(found.countryCodes(), (QStringList{QStringLiteral("in"), QStringLiteral("br")}));
    QCOMPARE(found.countries.first().artists.first().title, QStringLiteral("Mira Sol"));
    QCOMPARE(found.popularAlbums.items.first().title, QStringLiteral("Old Album"));
    QCOMPARE(found.decades.first().title, QStringLiteral("80s"));
}

void DailyListsTest::leavesOutUnusableEntries()
{
    const Result<DailyLists> lists = parseDailyLists(R"json({"format":1,"artists":[
        {"id":"not-an-id","name":"Nobody"},
        {"id":"10000000-0000-0000-0000-000000000001"},
        {"id":"10000000-0000-0000-0000-000000000002","name":"Mira Sol"}],
        "genres":[{"id":"jazz","name":"Jazz","songs":[]}]})json");
    QVERIFY(lists);
    QCOMPARE(lists.value().popularArtists.items.size(), 1);
    QVERIFY(lists.value().genres.isEmpty());
}

void DailyListsTest::refusesAnythingElse_data()
{
    QTest::addColumn<QByteArray>("payload");
    QTest::newRow("nothing") << QByteArray();
    QTest::newRow("not json") << QByteArray("<html>");
    QTest::newRow("later format") << QByteArray(R"json({"format":2})json");
    QTest::newRow("no entries") << QByteArray(R"json({"format":1,"artists":[]})json");
}

void DailyListsTest::refusesAnythingElse()
{
    QFETCH(QByteArray, payload);
    QVERIFY(!parseDailyLists(payload));
}

void DailyListsTest::findsAShelfByItsId()
{
    const DailyLists lists = parseDailyLists(lmp::test::dailyListsJson()).value();
    QCOMPARE(lists.shelf(DailyLists::TopSongs)->items.size(), 6);
    QCOMPARE(lists.shelf(QStringLiteral("genre-hip-hop"))->title, QStringLiteral("Hip-hop"));
    QCOMPARE(lists.shelf(QStringLiteral("decade-1980s"))->items.size(), 1);
    QCOMPARE(lists.shelf(DailyLists::PopularAlbums)->items.size(), 1);
    QVERIFY(!lists.shelf(QStringLiteral("genre-polka")));
}

void DailyListsTest::readsAReplacedFileAndSurvivesABrokenOne()
{
    const QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("daily.json"));
    const QDateTime firstDay(QDate(2026, 12, 1), QTime(6, 0));
    DailyListsStore store(path);

    const Result<DailyLists> none = store.load().result();
    QVERIFY(!none);
    QVERIFY(none.failure().kind == FailureKind::NotFound);

    writeFile(path, lmp::test::dailyListsJson(), firstDay);
    QCOMPARE(store.load().result().value().topSongs.items.size(), 6);

    writeFile(path, "{broken", firstDay.addDays(1));
    QCOMPARE(store.load().result().value().topSongs.items.size(), 6);

    writeFile(path, R"json({"format":1,"artists":[{"id":"10000000-0000-0000-0000-000000000002","name":"Mira Sol"}]})json",
              firstDay.addDays(2));
    QVERIFY(store.load().result().value().topSongs.items.isEmpty());
}

void DailyListsTest::aCountrysListsReplaceTheWorlds()
{
    const QTemporaryDir folder;
    const QDateTime day(QDate(2026, 12, 1), QTime(6, 0));
    writeFile(folder.filePath(QStringLiteral("daily.json")), lmp::test::dailyListsJson(), day);
    writeFile(folder.filePath(QStringLiteral("daily-in.json")), lmp::test::countryListsJson(), day);
    QString wanted = QStringLiteral("in");
    DailyListsStore store(folder.filePath(QStringLiteral("daily.json")), [&wanted] { return wanted; });

    const DailyLists india = store.load().result().value();
    QCOMPARE(india.country, QStringLiteral("in"));
    QCOMPARE(india.popularArtists.items.first().title, QStringLiteral("Asha Rao"));
    QCOMPARE(india.topSongs.items.size(), 1);
    QCOMPARE(india.topSongs.country, QStringLiteral("in"));
    QVERIFY(india.popularAlbums.country.isEmpty());
    // Nothing new from there: not the world's instead.
    QVERIFY(india.newReleases.items.isEmpty());
    QCOMPARE(india.genres.size(), 1);

    // Another country's page beside Home's own.
    QCOMPARE(store.load(QString()).result().value().topSongs.items.size(), 6);
    wanted.clear();
    QCOMPARE(store.load(QStringLiteral("in")).result().value().country, QStringLiteral("in"));

    // Named, but its file has not come; and a country without lists.
    for (const QString& missing : {QStringLiteral("br"), QStringLiteral("aq"), QString()}) {
        wanted = missing;
        const DailyLists world = store.load().result().value();
        QVERIFY(world.country.isEmpty());
        QCOMPARE(world.topSongs.items.size(), 6);
    }
}

QTEST_GUILESS_MAIN(DailyListsTest)
#include "tst_daily_lists.moc"
