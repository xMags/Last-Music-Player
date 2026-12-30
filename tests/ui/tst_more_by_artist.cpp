#include <QCoreApplication>
#include <QObject>
#include <QString>
#include <QTest>

#include "../core/AddonsFixture.h"
#include "../core/CatalogFixtures.h"
#include "core/addon/AddonPages.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "ui/catalog/MoreByArtist.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"

using lmp::core::Track;
using lmp::core::addon::AddonAbility;
using lmp::test::AddonsFixture;
using lmp::test::FakeHttpTransport;
using lmp::ui::MoreByArtist;
using lmp::ui::Route;

namespace {

const QString kArtistPath = QStringLiteral("/v1/artists/a-1");

FakeHttpTransport::Outcome artistWith(const QByteArray& releases)
{
    return FakeHttpTransport::ok(R"({"id":"a-1","name":"Mara Quill",)" + releases + "}");
}

FakeHttpTransport::Outcome artistOfThreeAlbums()
{
    return artistWith(R"("albums":[{"id":"r-1","title":"Evening Pier","artists":["Mara Quill"]},)"
                      R"({"id":"r-2","title":"Marble Stairs","artists":["Mara Quill"]},)"
                      R"({"id":"r-3","title":"Slow Tide","artists":["Mara Quill"]}])");
}

// Lets an answer reach the row.
void settle()
{
    for (int round = 0; round < 10; ++round) {
        QCoreApplication::processEvents();
    }
}

struct RowFixture {
    RowFixture()
        : catalogClient(addons.session.client)
        , catalog({catalogClient, addons.session.service, addons.accounts, addons.session.settings, addons.clock,
                   lmp::test::testTags()})
        , pages({.addons = addons.addons, .client = addons.addonClient, .country = [] { return QString(); }})
        , row({.catalog = catalog,
               .navigator = navigator,
               .opensArtists = [this] { return opensArtists; },
               .usesCatalogue = [] { return false; },
               .addonPages = &pages})
        , addonId(addons.add(QStringLiteral("one.example.test"), AddonAbility::Search | AddonAbility::Pages))
    {
    }

    [[nodiscard]] Track song(const QString& artist) const
    {
        Track track = AddonsFixture::addonSong(addonId, QStringLiteral("s-1"));
        track.artist = artist;
        track.artistCatalogId = QStringLiteral("a-1");
        return track;
    }

    void showBeside(const QString& title, const QString& artist, const QString& songArtist)
    {
        row.showBeside({.title = title, .artist = artist, .songs = {song(songArtist)}});
    }

    bool opensArtists = true;
    AddonsFixture addons;
    lmp::core::catalog::CatalogClient catalogClient;
    lmp::core::catalog::CatalogService catalog;
    lmp::core::addon::AddonPages pages;
    lmp::ui::Navigator navigator;
    MoreByArtist row;
    QString addonId;
};

} // namespace

// The row of an artist's other albums under an album's songs.
class MoreByArtistTest : public QObject {
    Q_OBJECT

private slots:
    void theOtherAlbumsAreShown();
    void theSinglesAreShownWithoutOtherAlbums();
    void aSharedAlbumHasNoRow();
    void songsOnThisPcHaveNoRow();
    void nothingIsAskedWithoutArtistPages();
    void aLateAnswerIsIgnored();
    void aFailureLeavesTheRowEmpty();
};

void MoreByArtistTest::theOtherAlbumsAreShown()
{
    RowFixture fixture;
    QVERIFY(!fixture.addonId.isEmpty());
    fixture.addons.transport().script(kArtistPath, artistOfThreeAlbums());
    fixture.showBeside(QStringLiteral("evening pier"), QStringLiteral("Mara Quill & Ivo Senn"),
                       QStringLiteral("Mara Quill, Ivo Senn"));
    QTRY_COMPARE(fixture.row.albums()->count(), 2);
    QVERIFY(fixture.row.title().contains(QStringLiteral("Mara Quill")));
    QVERIFY(!fixture.row.title().contains(QStringLiteral("Ivo Senn")));
    QCOMPARE(fixture.row.albums()->itemAt(0)->title, QStringLiteral("Marble Stairs"));

    fixture.row.openAlbum(1);
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::SourceAlbum);
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("title")), QStringLiteral("Slow Tide"));

    fixture.row.openAll();
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::ArtistSection);
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("section")), QStringLiteral("albums"));
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("artistName")), QStringLiteral("Mara Quill"));
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("catalogId")), QStringLiteral("a-1"));
}

void MoreByArtistTest::theSinglesAreShownWithoutOtherAlbums()
{
    RowFixture fixture;
    fixture.addons.transport().script(
        kArtistPath, artistWith(R"("albums":[{"id":"r-1","title":"Evening Pier","artists":["Mara Quill"]}],)"
                                R"("singles":[{"id":"r-4","title":"Fog Signal","artists":["Mara Quill"]}])"));
    fixture.showBeside(QStringLiteral("Evening Pier"), QStringLiteral("Mara Quill"), QStringLiteral("Mara Quill"));
    QTRY_COMPARE(fixture.row.albums()->count(), 1);
    fixture.row.openAll();
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("section")), QStringLiteral("singles"));
}

void MoreByArtistTest::aSharedAlbumHasNoRow()
{
    RowFixture fixture;
    fixture.showBeside(QStringLiteral("Hits"), QStringLiteral("Various Artists"), QStringLiteral("Mara Quill"));
    // Nor does a longer name that only begins the same.
    fixture.showBeside(QStringLiteral("Hits"), QStringLiteral("Mara Quillon"), QStringLiteral("Mara Quill"));
    fixture.showBeside(QStringLiteral("Hits"), QString(), QStringLiteral("Mara Quill"));
    QVERIFY(fixture.addons.transport().requests.isEmpty());
    QVERIFY(fixture.row.title().isEmpty());
}

void MoreByArtistTest::songsOnThisPcHaveNoRow()
{
    RowFixture fixture;
    Track song;
    song.artist = QStringLiteral("Mara Quill");
    song.filePath = QStringLiteral("C:/Music/song.flac");
    fixture.row.showBeside({.title = QStringLiteral("Evening Pier"), .artist = song.artist, .songs = {song}});
    QVERIFY(fixture.addons.transport().requests.isEmpty());
}

void MoreByArtistTest::nothingIsAskedWithoutArtistPages()
{
    RowFixture fixture;
    fixture.opensArtists = false;
    fixture.showBeside(QStringLiteral("Evening Pier"), QStringLiteral("Mara Quill"), QStringLiteral("Mara Quill"));
    QVERIFY(fixture.addons.transport().requests.isEmpty());
}

void MoreByArtistTest::aLateAnswerIsIgnored()
{
    RowFixture fixture;
    fixture.showBeside(QStringLiteral("Evening Pier"), QStringLiteral("Mara Quill"), QStringLiteral("Mara Quill"));
    QTRY_VERIFY(!fixture.addons.transport().requests.isEmpty());
    fixture.row.clear();
    QVERIFY(fixture.addons.transport().answer(kArtistPath, artistOfThreeAlbums()));
    settle();
    QCOMPARE(fixture.row.albums()->count(), 0);
    QVERIFY(fixture.row.title().isEmpty());
}

void MoreByArtistTest::aFailureLeavesTheRowEmpty()
{
    RowFixture fixture;
    const auto failure = FakeHttpTransport::failed(lmp::core::FailureKind::InvalidResponse, 500);
    fixture.addons.transport().script(kArtistPath, failure);
    fixture.addons.transport().script(QStringLiteral("/v1/search"), failure);
    fixture.showBeside(QStringLiteral("Evening Pier"), QStringLiteral("Mara Quill"), QStringLiteral("Mara Quill"));
    settle();
    QCOMPARE(fixture.row.albums()->count(), 0);
}

QTEST_GUILESS_MAIN(MoreByArtistTest)
#include "tst_more_by_artist.moc"
