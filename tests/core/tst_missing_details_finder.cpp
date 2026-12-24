#include <QDir>
#include <QFile>
#include <QObject>
#include <QPromise>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>
#include <optional>

#include "TempLibrary.h"
#include "core/db/FoundDetailsRepository.h"
#include "core/db/TrackRepository.h"
#include "core/library/ArtworkCache.h"
#include "core/library/MissingDetailsFinder.h"
#include "core/library/UserDataOperationGate.h"
#include "core/model/Track.h"

using lmp::core::AlbumLookup;
using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::FoundAlbum;
using lmp::core::MissingDetailsFinder;
using lmp::core::Result;
using lmp::core::Track;

namespace {

const QString kAddress = QStringLiteral("https://covers.example/1");
const QByteArray kPicture = QByteArray::fromHex("ffd8ffe000104a464946") + QByteArray(64, 'x');

} // namespace

// The background worker that fills in covers and album names: what is kept,
// and when it stops asking.
class MissingDetailsFinderTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aFoundCoverIsKeptOnThisPc();
    void anAlbumThatIsNotFoundIsNotAskedForAgain();
    void aCoverThatLeadsNowhereStillGivesTheAlbum();
    void aCoverIsLookedForAgainByTheAlbumFound();
    void somethingThatIsNoPictureIsNotKept();
    void nothingIsAskedWhenItIsNotAllowed();
    void switchingItOffDropsALateAnswer();
    void itPausesWhenNobodyAnswers();
    void songsScannedMeanwhileAreLookedUpToo();

private:
    void addFile(const QString& title, const QString& album);
    [[nodiscard]] QString coverOf(const QString& title);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<TempLibrary> m_library;
    std::unique_ptr<lmp::core::db::TrackRepository> m_tracks;
    std::unique_ptr<lmp::core::db::FoundDetailsRepository> m_details;
    std::unique_ptr<lmp::core::ArtworkCache> m_covers;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<MissingDetailsFinder> m_finder;

    bool m_allowed = true;
    // The albums asked for, in order.
    QStringList m_asked;
    Result<FoundAlbum> m_album = Failure::of(FailureKind::NotFound);
    Result<QByteArray> m_picture = Failure::of(FailureKind::NotFound);
    // While set, albums are answered only when the test finishes it.
    std::optional<QPromise<Result<FoundAlbum>>> m_heldAnswer;
};

void MissingDetailsFinderTest::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_library = std::make_unique<TempLibrary>();
    QVERIFY(m_library->ok());
    m_tracks = std::make_unique<lmp::core::db::TrackRepository>(m_library->database());
    m_details = std::make_unique<lmp::core::db::FoundDetailsRepository>(m_library->database());
    m_covers = std::make_unique<lmp::core::ArtworkCache>(m_folder->filePath(QStringLiteral("covers")), nullptr);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_allowed = true;
    m_asked.clear();
    m_album = FoundAlbum{.title = QStringLiteral("Daylight"), .coverUrl = kAddress};
    m_picture = kPicture;
    m_heldAnswer.reset();
    m_finder = std::make_unique<MissingDetailsFinder>(MissingDetailsFinder::Dependencies{
        .details = *m_details,
        .covers = *m_covers,
        .gate = *m_gate,
        .findAlbum =
            [this](const AlbumLookup& lookup) {
                m_asked.append(lookup.album);
                return m_heldAnswer ? m_heldAnswer->future() : QtFuture::makeReadyValueFuture(m_album);
            },
        .fetchPicture = [this](const QString&) { return QtFuture::makeReadyValueFuture(m_picture); },
        .allowed = [this]() { return m_allowed; }});
}

void MissingDetailsFinderTest::cleanup()
{
    m_finder.reset();
    m_details.reset();
    m_tracks.reset();
    m_library.reset();
}

void MissingDetailsFinderTest::addFile(const QString& title, const QString& album)
{
    Track file;
    file.title = title;
    file.artist = QStringLiteral("Mira Sol");
    file.album = album;
    file.filePath = QStringLiteral("C:/Music/%1.mp3").arg(title);
    QVERIFY(m_tracks->upsertLocalTrack(file, QStringLiteral("local|") + title));
}

QString MissingDetailsFinderTest::coverOf(const QString& title)
{
    const QByteArray sql = "SELECT ArtworkUrl FROM Tracks WHERE Title='" + title.toUtf8() + "';";
    return m_library->text(sql.constData());
}

void MissingDetailsFinderTest::aFoundCoverIsKeptOnThisPc()
{
    addFile(QStringLiteral("Sunrise"), QStringLiteral("Daylight"));
    QSignalSpy changed(m_finder.get(), &MissingDetailsFinder::changed);

    m_finder->update();

    QTRY_VERIFY(!m_finder->isRunning());
    const QUrl cover(coverOf(QStringLiteral("Sunrise")));
    QVERIFY(cover.isLocalFile());
    QFile file(cover.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), kPicture);
    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 8000);
}

void MissingDetailsFinderTest::anAlbumThatIsNotFoundIsNotAskedForAgain()
{
    addFile(QStringLiteral("Sunrise"), QStringLiteral("Daylight"));
    m_album = Failure::of(FailureKind::NotFound);

    m_finder->update();
    QTRY_VERIFY(!m_finder->isRunning());
    m_finder->update();

    QVERIFY(!m_finder->isRunning());
    QCOMPARE(m_asked.size(), 1);
    QCOMPARE(coverOf(QStringLiteral("Sunrise")), QString());
}

void MissingDetailsFinderTest::aCoverThatLeadsNowhereStillGivesTheAlbum()
{
    addFile(QStringLiteral("Loose"), QStringLiteral("Unknown Album"));
    m_picture = Failure::of(FailureKind::NotFound);

    m_finder->update();

    QTRY_VERIFY(!m_finder->isRunning());
    QCOMPARE(m_library->text("SELECT Album FROM Tracks;"), QStringLiteral("Daylight"));
    QCOMPARE(coverOf(QStringLiteral("Loose")), QString());
}

void MissingDetailsFinderTest::aCoverIsLookedForAgainByTheAlbumFound()
{
    addFile(QStringLiteral("Loose"), QStringLiteral("Unknown Album"));
    m_album = FoundAlbum{.title = QStringLiteral("Daylight"), .coverUrl = {}};

    m_finder->update();

    QTRY_VERIFY(!m_finder->isRunning());
    QCOMPARE(m_asked, (QStringList{QString(), QStringLiteral("Daylight")}));
}

void MissingDetailsFinderTest::somethingThatIsNoPictureIsNotKept()
{
    addFile(QStringLiteral("Sunrise"), QStringLiteral("Daylight"));
    m_picture = QByteArray("<html>Please sign in</html>");

    m_finder->update();

    QTRY_VERIFY(!m_finder->isRunning());
    QCOMPARE(coverOf(QStringLiteral("Sunrise")), QString());
    QVERIFY(QDir(m_folder->filePath(QStringLiteral("covers"))).isEmpty());
}

void MissingDetailsFinderTest::nothingIsAskedWhenItIsNotAllowed()
{
    addFile(QStringLiteral("Sunrise"), QStringLiteral("Daylight"));
    m_allowed = false;

    m_finder->update();

    QVERIFY(!m_finder->isRunning());
    QVERIFY(m_asked.isEmpty());
}

void MissingDetailsFinderTest::switchingItOffDropsALateAnswer()
{
    addFile(QStringLiteral("Sunrise"), QStringLiteral("Daylight"));
    m_heldAnswer.emplace();
    m_heldAnswer->start();
    m_finder->update();
    QCOMPARE(m_asked.size(), 1);

    m_allowed = false;
    m_finder->update();
    QVERIFY(!m_finder->isRunning());
    m_heldAnswer->addResult(m_album);
    m_heldAnswer->finish();
    QTest::qWait(50);

    QCOMPARE(m_library->number("SELECT COUNT(*) FROM FoundDetails;"), 0);
    QCOMPARE(coverOf(QStringLiteral("Sunrise")), QString());
}

void MissingDetailsFinderTest::itPausesWhenNobodyAnswers()
{
    for (int number = 0; number < MissingDetailsFinder::MaxFailures + 2; ++number) {
        addFile(QStringLiteral("Song %1").arg(number), QStringLiteral("Album %1").arg(number));
    }
    m_album = Failure::of(FailureKind::Timeout);

    m_finder->update();

    QTRY_VERIFY(!m_finder->isRunning());
    QCOMPARE(m_asked.size(), MissingDetailsFinder::MaxFailures);
    // None of them counts as looked up.
    QCOMPARE(m_library->number("SELECT COUNT(*) FROM FoundDetails;"), 0);
}

void MissingDetailsFinderTest::songsScannedMeanwhileAreLookedUpToo()
{
    addFile(QStringLiteral("Sunrise"), QStringLiteral("Daylight"));
    m_finder->update();
    addFile(QStringLiteral("Dusk"), QStringLiteral("Evening"));
    m_finder->update();

    QTRY_VERIFY(!m_finder->isRunning());
    QCOMPARE(m_asked, (QStringList{QStringLiteral("Daylight"), QStringLiteral("Evening")}));
}

QTEST_GUILESS_MAIN(MissingDetailsFinderTest)
#include "tst_missing_details_finder.moc"
