#include <QCoreApplication>
#include <QObject>
#include <QString>
#include <QTest>

#include <algorithm>

#include "../core/CatalogFixtures.h"
#include "../core/FakePlaybackClock.h"
#include "../core/ModeServiceFixture.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "ui/catalog/MoreLikeThis.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"

using lmp::core::Track;
using lmp::test::FakeHttpTransport;
using lmp::ui::MoreLikeThis;
using lmp::ui::Route;

namespace {

const QString kMorePath = QStringLiteral("/v1/music/catalog/albums/more");

FakeHttpTransport::Outcome oneAlbum()
{
    return FakeHttpTransport::ok(lmp::test::json(
        "{'relatedAlbums':[{'resourceType':'album','provider':'tag-a','catalogId':'42','title':'Slow Tide',"
        "'artistName':'Ivo Senn'}],'otherVersions':[],'appearsOn':[]}"));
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
        : client(modes.session.client)
        , catalog({client, modes.session.service, modes.accounts, modes.session.settings, clock, lmp::test::testTags()})
        , row({.catalog = catalog, .navigator = navigator, .usesCatalogue = [this] { return usesCatalogue; }})
    {
    }

    [[nodiscard]] FakeHttpTransport& transport() { return modes.session.transport; }

    [[nodiscard]] qsizetype timesAsked()
    {
        const auto& requests = transport().requests;
        return std::count_if(requests.cbegin(), requests.cend(),
                             [](const auto& request) { return request.url.path() == kMorePath; });
    }

    void showBeside(const QString& songAddress)
    {
        Track song;
        song.artist = QStringLiteral("Mara Quill");
        song.sourceUrl = songAddress;
        row.showBeside({.identity = {QStringLiteral("7"), {}, QStringLiteral("Evening Pier"), {}},
                        .artist = song.artist,
                        .songs = {song}});
    }

    bool usesCatalogue = true;
    lmp::test::ModeServiceFixture modes;
    FakePlaybackClock clock;
    lmp::core::catalog::CatalogClient client;
    lmp::core::catalog::CatalogService catalog;
    lmp::ui::Navigator navigator;
    MoreLikeThis row;
};

const QString kOnlineSong = QStringLiteral("https://catalog.example.test/songs/1");

} // namespace

// The row of albums like the one on screen.
class MoreLikeThisTest : public QObject {
    Q_OBJECT

private slots:
    void theAlbumsAreShownAndOpen();
    void onlyTheCatalogueIsAsked();
    void aLateAnswerIsIgnored();
    void aFailureLeavesTheRowEmpty();
};

void MoreLikeThisTest::theAlbumsAreShownAndOpen()
{
    RowFixture fixture;
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    fixture.transport().script(kMorePath, oneAlbum());
    fixture.showBeside(kOnlineSong);
    QTRY_COMPARE(fixture.row.albums()->count(), 1);

    fixture.row.openAlbum(0);
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::CatalogDetail);
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("id")), QStringLiteral("42"));
}

void MoreLikeThisTest::onlyTheCatalogueIsAsked()
{
    RowFixture fixture;
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    // An album of files on this PC.
    fixture.showBeside(QString());
    fixture.usesCatalogue = false;
    fixture.showBeside(kOnlineSong);
    settle();
    QCOMPARE(fixture.timesAsked(), 0);
}

void MoreLikeThisTest::aLateAnswerIsIgnored()
{
    RowFixture fixture;
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    fixture.showBeside(kOnlineSong);
    QTRY_COMPARE(fixture.timesAsked(), 1);
    fixture.row.clear();
    QVERIFY(fixture.transport().answer(kMorePath, oneAlbum()));
    settle();
    QCOMPARE(fixture.row.albums()->count(), 0);
}

void MoreLikeThisTest::aFailureLeavesTheRowEmpty()
{
    RowFixture fixture;
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    fixture.transport().script(kMorePath, FakeHttpTransport::failed(lmp::core::FailureKind::InvalidResponse, 500));
    fixture.showBeside(kOnlineSong);
    QTRY_COMPARE(fixture.timesAsked(), 1);
    settle();
    QCOMPARE(fixture.row.albums()->count(), 0);
}

QTEST_GUILESS_MAIN(MoreLikeThisTest)
#include "tst_more_like_this.moc"
