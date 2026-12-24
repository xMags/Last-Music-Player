#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>

#include <algorithm>
#include <optional>

#include "SongListFixture.h"
#include "core/melometa/SongList.h"
#include "core/melometa/WordIndex.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::melometa::ListedSong;
using lmp::core::melometa::searchWords;
using lmp::core::melometa::SongList;
using lmp::test::fixtureId;
using lmp::test::FixtureSong;
using lmp::test::packedLines;
using lmp::test::packedSongList;

namespace {

[[nodiscard]] QList<FixtureSong> someSongs()
{
    return {
        {QStringLiteral("Blinding Lights"), QStringLiteral("The Weeknd"), QStringLiteral("After Hours"), 7500},
        {QStringLiteral("Get Lucky"), QStringLiteral("Daft Punk feat. Pharrell Williams"),
         QStringLiteral("Random Access Memories"), 6000, QStringLiteral("Daft Punk")},
        {QStringLiteral("One More Time"), QStringLiteral("Daft Punk"), QStringLiteral("Discovery"), 5000},
        {QStringLiteral("Don’t Stop Believin’"), QStringLiteral("Journey"), QStringLiteral("Escape"), 4000},
        {QStringLiteral("アイドル"), QStringLiteral("YOASOBI"), QStringLiteral("アイドル"), 900},
        {QStringLiteral("Lights"), QStringLiteral("Somebody Else"), QString(), 10},
    };
}

[[nodiscard]] QStringList titles(const QList<ListedSong>& songs)
{
    QStringList names;
    for (const ListedSong& song : songs) {
        names.append(song.title);
    }
    return names;
}

// Whether one of `accepted` ("a;b") stands in `text` as whole words.
[[nodiscard]] bool names(const QString& text, const QString& accepted)
{
    const QString padded = QLatin1Char(' ') + searchWords(text).join(QLatin1Char(' ')) + QLatin1Char(' ');
    const QStringList choices = accepted.split(QLatin1Char(';'));
    return std::any_of(choices.cbegin(), choices.cend(), [&padded](const QString& choice) {
        const QString wanted = searchWords(choice).join(QLatin1Char(' '));
        const bool latin = std::all_of(choice.cbegin(), choice.cend(), [](QChar letter) { return letter.unicode() < 128; });
        return !wanted.isEmpty()
            && padded.contains(latin ? QLatin1Char(' ') + wanted + QLatin1Char(' ') : wanted);
    });
}

} // namespace

// The song list on this PC: reading its file and finding songs, artists and
// albums in it.
class SongListTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void readsTheWholeSong();
    void findsSongs_data();
    void findsSongs();
    void namesArtistsByTheirOwnCredit();
    void findsAlbumsByTitleAndArtist();
    void listsAnArtistsSongs();
    void refusesDamagedFiles_data();
    void refusesDamagedFiles();
    void realListPassesTheSearchTest();

private:
    std::optional<SongList> m_list;
};

void SongListTest::initTestCase()
{
    Result<SongList> read = SongList::read(packedSongList(someSongs()));
    QVERIFY(read.isOk());
    m_list = std::move(read).value();
    QCOMPARE(m_list->size(), std::size_t(6));
}

void SongListTest::readsTheWholeSong()
{
    const QList<ListedSong> found = m_list->findSongs(QStringLiteral("get lucky"), 1);
    QCOMPARE(found.size(), 1);
    const ListedSong& song = found.constFirst();
    QCOMPARE(song.title, QStringLiteral("Get Lucky"));
    QCOMPARE(song.artistName, QStringLiteral("Daft Punk feat. Pharrell Williams"));
    QCOMPARE(song.artistId, fixtureId(QStringLiteral("Daft Punk")));
    QCOMPARE(song.albumTitle, QStringLiteral("Random Access Memories"));
    QCOMPARE(song.coverUrl, QStringLiteral("https://coverartarchive.org/release/%1/123-500")
                                .arg(fixtureId(QStringLiteral("Random Access Memories"))));
    QCOMPARE(song.listeners, 6000);
    QCOMPARE(song.quality, 1.0);

    const ListedSong bare = m_list->findSongs(QStringLiteral("lights somebody"), 1).constFirst();
    QVERIFY(bare.albumTitle.isEmpty());
    QVERIFY(bare.coverUrl.isEmpty());
}

void SongListTest::findsSongs_data()
{
    QTest::addColumn<QString>("query");
    QTest::addColumn<QString>("first");
    QTest::newRow("exact") << QStringLiteral("One More Time") << QStringLiteral("One More Time");
    QTest::newRow("title and artist") << QStringLiteral("daft punk one more") << QStringLiteral("One More Time");
    QTest::newRow("half a word") << QStringLiteral("blindi") << QStringLiteral("Blinding Lights");
    QTest::newRow("a typo") << QStringLiteral("blinding lihgts") << QStringLiteral("Blinding Lights");
    QTest::newRow("typos in every word") << QStringLiteral("blindng ligths") << QStringLiteral("Blinding Lights");
    QTest::newRow("no apostrophe") << QStringLiteral("dont stop") << QStringLiteral("Don’t Stop Believin’");
    QTest::newRow("another script") << QStringLiteral("アイドル") << QStringLiteral("アイドル");
    QTest::newRow("unknown") << QStringLiteral("zzzzqqqq") << QString();
    QTest::newRow("nothing but marks") << QStringLiteral("?!") << QString();
}

void SongListTest::findsSongs()
{
    QFETCH(QString, query);
    QFETCH(QString, first);
    QCOMPARE(titles(m_list->findSongs(query, 5)).value(0), first);
}

void SongListTest::namesArtistsByTheirOwnCredit()
{
    const auto found = m_list->findArtists(QStringLiteral("daft punk"), 5);
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.constFirst().name, QStringLiteral("Daft Punk"));
    QCOMPARE(found.constFirst().id, fixtureId(QStringLiteral("Daft Punk")));
}

void SongListTest::findsAlbumsByTitleAndArtist()
{
    const auto found = m_list->findAlbums(QStringLiteral("discovery daft"), 5);
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.constFirst().title, QStringLiteral("Discovery"));
    QCOMPARE(found.constFirst().artistName, QStringLiteral("Daft Punk"));
    QCOMPARE(found.constFirst().releaseId, fixtureId(QStringLiteral("Discovery")));
}

void SongListTest::listsAnArtistsSongs()
{
    const QString artist = fixtureId(QStringLiteral("Daft Punk"));
    QCOMPARE(titles(m_list->songsBy(artist, 10)), (QStringList{QStringLiteral("Get Lucky"), QStringLiteral("One More Time")}));
    QCOMPARE(m_list->songsBy(artist, 1).size(), 1);
    QVERIFY(m_list->songsBy(QStringLiteral("not an id"), 10).isEmpty());
}

void SongListTest::refusesDamagedFiles_data()
{
    QTest::addColumn<QByteArray>("file");
    const QByteArray good = packedSongList(someSongs());
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("cut short") << good.first(good.size() / 2);
    QTest::newRow("a web page") << QByteArray("<!DOCTYPE html><html></html>");
    QTest::newRow("another version") << packedLines(QByteArray("melometa-songs\t2\t0\t0\t1\nx\n"));
    QTest::newRow("missing lines") << packedLines(QByteArray("melometa-songs\t1\t0\t0\t3\n"));
    QTest::newRow("line out of range")
        << packedLines(QByteArray("melometa-songs\t1\t0\t0\t1\nAAAAAAAAAAAAAAAAAAAAAA\t5\t-1\t9\tSong\n"));
    QTest::newRow("bad id") << packedLines(QByteArray("melometa-songs\t1\t0\t0\t1\nabc\t-1\t-1\t9\tSong\n"));
}

void SongListTest::refusesDamagedFiles()
{
    QFETCH(QByteArray, file);
    const Result<SongList> read = SongList::read(file);
    QVERIFY(!read.isOk());
    QCOMPARE(read.failure().kind, FailureKind::InvalidResponse);
}

// The search test on the full list, run by hand: LMP_SONG_LIST names the
// list file and LMP_SEARCH_SETS the search sets, separated by ";". Their
// lines are "kind|query|accepted titles|accepted artists".
void SongListTest::realListPassesTheSearchTest()
{
    const QString path = qEnvironmentVariable("LMP_SONG_LIST");
    if (path.isEmpty()) {
        QSKIP("LMP_SONG_LIST is not set");
    }
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QElapsedTimer timer;
    timer.start();
    const Result<SongList> read = SongList::read(file.readAll());
    QVERIFY(read.isOk());
    qInfo() << "read" << read.value().size() << "songs in" << timer.elapsed() << "ms";

    for (const QString& setPath : qEnvironmentVariable("LMP_SEARCH_SETS").split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        QFile set(setPath);
        QVERIFY(set.open(QIODevice::ReadOnly));
        int searches = 0;
        int right = 0;
        qint64 longest = 0;
        for (const QString& line : QString::fromUtf8(set.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            const QStringList fields = line.trimmed().split(QLatin1Char('|'));
            const bool wantsArtist = fields.value(0) == QLatin1StringView("Artist");
            timer.restart();
            const auto songs = read.value().findSongs(fields.value(1), 3);
            const auto artists = read.value().findArtists(fields.value(1), 3);
            (void)read.value().findAlbums(fields.value(1), 3);
            longest = std::max(longest, timer.elapsed());
            const bool found = wantsArtist
                ? std::any_of(artists.cbegin(), artists.cend(),
                              [&fields](const auto& artist) { return names(artist.name, fields.value(3)); })
                : std::any_of(songs.cbegin(), songs.cend(), [&fields](const ListedSong& song) {
                      return names(song.title, fields.value(2)) && names(song.artistName, fields.value(3));
                  });
            ++searches;
            right += found ? 1 : 0;
            if (!found) {
                qInfo() << "missed" << fields.value(1) << titles(songs);
            }
        }
        qInfo() << setPath << right << "of" << searches << "right, slowest" << longest << "ms";
        QVERIFY(right * 100 >= searches * 85);
    }
}

QTEST_GUILESS_MAIN(SongListTest)
#include "tst_song_list.moc"
