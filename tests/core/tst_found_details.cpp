#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QTest>

#include <memory>

#include "TempLibrary.h"
#include "core/db/FoundDetailsRepository.h"
#include "core/db/TrackRepository.h"
#include "core/model/CatalogSourceKey.h"
#include "core/model/Track.h"

using lmp::core::AlbumLookup;
using lmp::core::Track;
using lmp::core::db::FoundDetailsRepository;
using lmp::core::db::TrackRepository;

namespace {

const QString kCover = QStringLiteral("file:///C:/covers/found.jpg");
const QString kNoAlbum = QStringLiteral("Unknown Album");

[[nodiscard]] Track fileOf(const QString& title, const QString& album, const QString& cover = {})
{
    Track file;
    file.title = title;
    file.artist = QStringLiteral("Mira Sol");
    file.album = album;
    file.artworkUrl = cover;
    file.filePath = QStringLiteral("C:/Music/%1.mp3").arg(title);
    return file;
}

} // namespace

// What was found online for files without a cover or an album name: which
// files are looked up, and that a file's own details always win.
class FoundDetailsTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void anAlbumIsLookedUpOnce();
    void completeAndUnknownFilesAreNotLookedUp();
    void aLookupIsNotRepeatedUntilItIsOld();
    void aFoundCoverReachesEverySongOfTheAlbum();
    void aSongWithoutAnAlbumGetsBoth();
    void aNewScanKeepsWhatWasFound();
    void aFileTaggedAnewLosesWhatWasFoundForItsOldTags();
    void aFilesOwnCoverStays();
    void aSongReadEarlierGetsWhatWasFound();

private:
    void scan(const QList<Track>& files);
    [[nodiscard]] QString shown(const char* column, const QString& title);

    const QDateTime m_now = QDateTime::fromSecsSinceEpoch(1'800'000'000);
    std::unique_ptr<TempLibrary> m_library;
    std::unique_ptr<TrackRepository> m_tracks;
    std::unique_ptr<FoundDetailsRepository> m_details;
};

void FoundDetailsTest::init()
{
    m_details.reset();
    m_tracks.reset();
    m_library = std::make_unique<TempLibrary>();
    QVERIFY(m_library->ok());
    m_tracks = std::make_unique<TrackRepository>(m_library->database());
    m_details = std::make_unique<FoundDetailsRepository>(m_library->database());
}

void FoundDetailsTest::scan(const QList<Track>& files)
{
    QStringList keys;
    for (const Track& file : files) {
        keys.append(QStringLiteral("local|") + file.title);
        QVERIFY(m_tracks->upsertLocalTrack(file, keys.last()));
    }
    QVERIFY(m_tracks->completeLocalScan(keys));
}

QString FoundDetailsTest::shown(const char* column, const QString& title)
{
    const QByteArray sql = QByteArray("SELECT ") + column + " FROM Tracks WHERE Title='" + title.toUtf8() + "';";
    return m_library->text(sql.constData());
}

void FoundDetailsTest::anAlbumIsLookedUpOnce()
{
    scan({fileOf(QStringLiteral("Sunrise"), QStringLiteral("Daylight")),
          fileOf(QStringLiteral("Noon"), QStringLiteral("Daylight")), fileOf(QStringLiteral("Loose"), kNoAlbum),
          fileOf(QStringLiteral("Other"), kNoAlbum)});

    const QList<AlbumLookup> wanted = m_details->incomplete(m_now);

    QCOMPARE(wanted.size(), 3);
    const QString artist = QStringLiteral("Mira Sol");
    QVERIFY(wanted.contains({artist, QStringLiteral("Daylight"), QStringLiteral("Noon")}));
    QVERIFY(wanted.contains({artist, QString(), QStringLiteral("Loose")}));
    QVERIFY(wanted.contains({artist, QString(), QStringLiteral("Other")}));
}

void FoundDetailsTest::completeAndUnknownFilesAreNotLookedUp()
{
    Track nobody = fileOf(QStringLiteral("Nobody"), kNoAlbum);
    nobody.artist = QStringLiteral("Unknown Artist");
    scan({fileOf(QStringLiteral("Whole"), QStringLiteral("Daylight"), QStringLiteral("file:///own.jpg")), nobody,
          fileOf(QStringLiteral("Gone"), QStringLiteral("Dusk"))});
    scan({fileOf(QStringLiteral("Whole"), QStringLiteral("Daylight"), QStringLiteral("file:///own.jpg")), nobody});

    QVERIFY(m_details->incomplete(m_now).isEmpty());
}

void FoundDetailsTest::aLookupIsNotRepeatedUntilItIsOld()
{
    scan({fileOf(QStringLiteral("Sunrise"), QStringLiteral("Daylight"))});
    const AlbumLookup lookup = m_details->incomplete(m_now).value(0);
    QVERIFY(m_details->save(lookup, {}, {}, m_now));

    QVERIFY(m_details->incomplete(m_now.addDays(-30)).isEmpty());
    QCOMPARE(m_details->incomplete(m_now.addDays(1)).size(), 1);
}

void FoundDetailsTest::aFoundCoverReachesEverySongOfTheAlbum()
{
    scan({fileOf(QStringLiteral("Sunrise"), QStringLiteral("Daylight")),
          fileOf(QStringLiteral("Noon"), QStringLiteral("Daylight")),
          fileOf(QStringLiteral("Dusk"), QStringLiteral("Evening"))});

    // The name the service uses doesn't replace the file's own.
    QVERIFY(m_details->save({QStringLiteral("Mira Sol"), QStringLiteral("Daylight"), QStringLiteral("Noon")},
                            QStringLiteral("DAYLIGHT"), kCover, m_now));

    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Sunrise")), kCover);
    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Noon")), kCover);
    QCOMPARE(shown("Album", QStringLiteral("Noon")), QStringLiteral("Daylight"));
    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Dusk")), QString());
}

void FoundDetailsTest::aSongWithoutAnAlbumGetsBoth()
{
    scan({fileOf(QStringLiteral("Loose"), kNoAlbum), fileOf(QStringLiteral("Other"), kNoAlbum)});

    QVERIFY(m_details->save({QStringLiteral("Mira Sol"), {}, QStringLiteral("Loose")}, QStringLiteral("Daylight"),
                            kCover, m_now));

    QCOMPARE(shown("Album", QStringLiteral("Loose")), QStringLiteral("Daylight"));
    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Loose")), kCover);
    QCOMPARE(shown("Album", QStringLiteral("Other")), kNoAlbum);
}

void FoundDetailsTest::aNewScanKeepsWhatWasFound()
{
    const QList<Track> files{fileOf(QStringLiteral("Loose"), kNoAlbum)};
    scan(files);
    const QString artist = QStringLiteral("Mira Sol");
    // First only the name, then the cover under that name.
    QVERIFY(m_details->save({artist, {}, QStringLiteral("Loose")}, QStringLiteral("Daylight"), {}, m_now));
    QCOMPARE(m_details->incomplete(m_now.addDays(-1)),
             (QList<AlbumLookup>{{artist, QStringLiteral("Daylight"), QStringLiteral("Loose")}}));
    QVERIFY(m_details->save({artist, QStringLiteral("Daylight"), QStringLiteral("Loose")}, {}, kCover, m_now));

    scan(files);

    QCOMPARE(shown("Album", QStringLiteral("Loose")), QStringLiteral("Daylight"));
    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Loose")), kCover);
}

void FoundDetailsTest::aFileTaggedAnewLosesWhatWasFoundForItsOldTags()
{
    scan({fileOf(QStringLiteral("Sunrise"), QStringLiteral("Daylight"))});
    QVERIFY(m_details->save({QStringLiteral("Mira Sol"), QStringLiteral("Daylight"), QStringLiteral("Sunrise")}, {},
                            kCover, m_now));

    scan({fileOf(QStringLiteral("Sunrise"), QStringLiteral("Evening"))});

    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Sunrise")), QString());
    QCOMPARE(m_details->incomplete(m_now.addDays(-1)).size(), 1);
}

void FoundDetailsTest::aFilesOwnCoverStays()
{
    const QString own = QStringLiteral("file:///own.jpg");
    scan({fileOf(QStringLiteral("Sunrise"), QStringLiteral("Daylight"), own),
          fileOf(QStringLiteral("Noon"), QStringLiteral("Daylight"))});

    QVERIFY(m_details->save({QStringLiteral("Mira Sol"), QStringLiteral("Daylight"), QStringLiteral("Noon")}, {},
                            kCover, m_now));

    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Sunrise")), own);
    QCOMPARE(shown("ArtworkUrl", QStringLiteral("Noon")), kCover);
}

void FoundDetailsTest::aSongReadEarlierGetsWhatWasFound()
{
    Track queued = fileOf(QStringLiteral("Loose"), kNoAlbum);
    Track own = fileOf(QStringLiteral("Whole"), QStringLiteral("Dusk"), QStringLiteral("file:///own.jpg"));
    QVERIFY(m_tracks->upsertLocalTrack(queued, lmp::core::catalogSourceKey(queued)));
    QVERIFY(m_tracks->upsertLocalTrack(own, lmp::core::catalogSourceKey(own)));
    QVERIFY(m_details->save({.artist = QStringLiteral("Mira Sol"), .album = {}, .title = QStringLiteral("Loose")},
                            QStringLiteral("Daylight"), kCover, m_now));

    m_details->fillIn(queued);
    m_details->fillIn(own);

    QCOMPARE(queued.artworkUrl, kCover);
    QCOMPARE(queued.album, QStringLiteral("Daylight"));
    QCOMPARE(own.artworkUrl, QStringLiteral("file:///own.jpg"));
    QCOMPARE(own.album, QStringLiteral("Dusk"));
}

QTEST_GUILESS_MAIN(FoundDetailsTest)
#include "tst_found_details.moc"
