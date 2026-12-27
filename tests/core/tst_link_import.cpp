#include <QFuture>
#include <QObject>
#include <QTest>

#include <optional>

#include "CatalogFixtures.h"
#include "ModeServiceFixture.h"
#include "core/catalog/CatalogClient.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/TrackRepository.h"
#include "core/library/LinkImportService.h"
#include "core/library/UserDataOperationGate.h"
#include "core/remote/RemoteMusicService.h"

using lmp::core::Result;
using lmp::core::Track;
using lmp::test::json;

namespace {

Track remoteSong(const QString& id)
{
    Track track;
    track.title = QStringLiteral("Song ") + id;
    track.artist = QStringLiteral("Artist");
    track.sourceKind = QStringLiteral("remote");
    track.sourceTag = QStringLiteral("tag-b");
    track.remoteId = QStringLiteral("tag-b:") + id;
    track.sourceUrl = QStringLiteral("https://music.example.test/") + id;
    return track;
}

} // namespace

// Importing an album or playlist link: what the account service answers, and
// how the songs are kept in the library on this PC.
class LinkImportTest : public QObject {
    Q_OBJECT

private slots:
    void importedAlbumAndPlaylistAreStored();
    void accountImportIsReadAsTheReferenceDoes();
};

void LinkImportTest::importedAlbumAndPlaylistAreStored()
{
    lmp::test::ModeServiceFixture modes;
    modes.modes.start();
    lmp::core::db::Database& database = modes.library.database();
    lmp::core::db::TrackRepository tracks(database);
    lmp::core::db::CollectionRepository collections(database);
    lmp::core::db::GroupQueries groups(database);
    lmp::core::catalog::CatalogClient catalog(modes.session.client);
    lmp::core::remote::RemoteMusicService remoteMusic(
        {modes.modes, modes.session.service, modes.session.client, catalog});
    lmp::core::UserDataOperationGate gate;
    lmp::core::LinkImportService importer({remoteMusic, tracks, collections, gate});

    lmp::core::ImportedCollection album;
    album.title = QStringLiteral("Night Album");
    album.artist = QStringLiteral("Artist");
    album.provider = QStringLiteral("Tag-B");
    album.sourceUrl = QStringLiteral("https://music.example.test/album/1");
    album.kind = QStringLiteral("album");
    album.tracks = {remoteSong(QStringLiteral("1")), remoteSong(QStringLiteral("2"))};
    const Result<lmp::core::ImportOutcome> stored = importer.store(album);
    QVERIFY(stored.isOk());
    QCOMPARE(stored.value().kind, QStringLiteral("album-collection"));
    QCOMPARE(stored.value().key, QStringLiteral("import|tag-b|https://music.example.test/album/1"));
    QCOMPARE(stored.value().songCount, 2);
    // Importing again replaces the songs, under the same key.
    album.tracks = {remoteSong(QStringLiteral("3"))};
    QCOMPARE(importer.store(album).value().key, stored.value().key);

    lmp::core::ImportedCollection playlist = album;
    playlist.kind = QStringLiteral("playlist");
    const Result<lmp::core::ImportOutcome> listed = importer.store(playlist);
    QVERIFY(listed.isOk());
    QCOMPARE(listed.value().key, QStringLiteral("import-playlist|tag-b|https://music.example.test/album/1"));
    bool found = false;
    for (const Track& entry : groups.loadPlaylists()) {
        found = found || entry.title == QStringLiteral("Night Album");
    }
    QVERIFY(found);

    // Refused while user data is being cleaned up; in Offline mode the link is
    // not even asked for.
    QVERIFY(gate.closeAdmissions());
    QCOMPARE(importer.store(album).failure().kind, lmp::core::FailureKind::Cancelled);
    gate.reopen();
    QFuture<Result<lmp::core::ImportOutcome>> refused = importer.importLink(QStringLiteral("https://music.example.test/a"));
    QTRY_VERIFY(refused.isFinished());
    QCOMPARE(refused.result().failure().kind, lmp::core::FailureKind::NotAvailable);
}

void LinkImportTest::accountImportIsReadAsTheReferenceDoes()
{
    const std::optional<lmp::core::ImportedCollection> named = lmp::core::parseAccountImport(
        json("{'album':{'title':'Road Trip','artist':'Various'},'results':[{'id':'tag-b:1','provider':'tag-b',"
             "'title':'One','album':'A','sourceUrl':'https://music.example.test/1'}]}"),
        QStringLiteral("https://music.example.test/list"));
    QVERIFY(named.has_value());
    QCOMPARE(named->title, QStringLiteral("Road Trip"));
    QCOMPARE(named->artist, QStringLiteral("Various"));
    QCOMPARE(named->kind, QStringLiteral("playlist"));
    // Without a title, the songs' most common album names it.
    const std::optional<lmp::core::ImportedCollection> byAlbum = lmp::core::parseAccountImport(
        json("{'tracks':[{'id':'tag-b:1','provider':'tag-b','title':'One','album':'Blue','sourceUrl':'https://music.example.test/1'},"
             "{'id':'tag-b:2','provider':'tag-b','title':'Two','album':'Blue','sourceUrl':'https://music.example.test/2'},"
             "{'id':'tag-b:3','provider':'tag-b','title':'Three','album':'Red','sourceUrl':'https://music.example.test/3'}]}"),
        QStringLiteral("https://music.example.test/list"));
    QVERIFY(byAlbum.has_value());
    QCOMPARE(byAlbum->title, QStringLiteral("Blue"));
    QVERIFY(!lmp::core::parseAccountImport(json("{'results':[]}"), QString()).has_value());
}

QTEST_GUILESS_MAIN(LinkImportTest)
#include "tst_link_import.moc"
