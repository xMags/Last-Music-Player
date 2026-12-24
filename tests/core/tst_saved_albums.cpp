#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include "CatalogFixtures.h"
#include "ModeServiceFixture.h"
#include "core/catalog/CatalogClient.h"
#include "core/db/CollectionRepository.h"
#include "core/db/TrackRepository.h"
#include "core/library/CollectionActions.h"
#include "core/library/LinkImportService.h"
#include "core/library/SavedAlbums.h"
#include "core/library/UserDataOperationGate.h"
#include "core/remote/RemoteMusicService.h"

using lmp::core::AlbumToSave;
using lmp::core::CollectionActions;
using lmp::core::Track;

namespace {

const QString kAlbumUrl = QStringLiteral("https://albums.example.test/release-group/1");

Track foundSong(const QString& id)
{
    Track track;
    track.title = QStringLiteral("Song ") + id;
    track.artist = QStringLiteral("Mira Sol");
    track.sourceKind = QStringLiteral("remote");
    track.remoteId = id;
    track.sourceUrl = QStringLiteral("https://albums.example.test/recording/") + id;
    return track;
}

struct SavedAlbumsFixture {
    lmp::test::ModeServiceFixture modes;
    lmp::core::db::TrackRepository tracks{modes.library.database()};
    lmp::core::db::CollectionRepository collections{modes.library.database()};
    lmp::core::catalog::CatalogClient catalog{modes.session.client};
    lmp::core::remote::RemoteMusicService remote{
        {modes.modes, modes.session.service, modes.session.client, catalog, modes.provider}};
    lmp::core::UserDataOperationGate gate;
    lmp::core::LinkImportService importer{{remote, tracks, collections, gate}};
    CollectionActions actions{collections, gate};
    lmp::core::SavedAlbums albums{importer, collections, actions};

    AlbumToSave album{.title = QStringLiteral("Night Album"),
                      .artist = QStringLiteral("Mira Sol"),
                      .artworkUrl = {},
                      .sourceUrl = kAlbumUrl,
                      .tracks = {foundSong(QStringLiteral("1")), foundSong(QStringLiteral("2"))}};
};

} // namespace

// Albums Melometa found, saved in the library on this PC.
class SavedAlbumsTest : public QObject {
    Q_OBJECT

private slots:
    void savesOnceAndRemoves();
    void refusesDuringACleanupAndWithoutAnAddress();
};

void SavedAlbumsTest::savesOnceAndRemoves()
{
    SavedAlbumsFixture fixture;
    QSignalSpy changed(&fixture.actions, &CollectionActions::albumsChanged);
    QVERIFY(!fixture.albums.isSaved(kAlbumUrl));

    QVERIFY(fixture.albums.save(fixture.album).isOk());
    QVERIFY(fixture.albums.save(fixture.album).isOk());
    QVERIFY(fixture.albums.isSaved(kAlbumUrl));
    QCOMPARE(changed.count(), 2);
    QCOMPARE(fixture.modes.library.number("SELECT COUNT(*) FROM Albums;"), 1);
    QCOMPARE(fixture.modes.library.number("SELECT COUNT(*) FROM AlbumTracks;"), 2);

    QVERIFY(fixture.albums.remove(kAlbumUrl).isOk());
    QVERIFY(!fixture.albums.isSaved(kAlbumUrl));
    QCOMPARE(changed.count(), 3);
    QCOMPARE(fixture.modes.library.number("SELECT COUNT(*) FROM Tracks;"), 0);
}

void SavedAlbumsTest::refusesDuringACleanupAndWithoutAnAddress()
{
    SavedAlbumsFixture fixture;
    QVERIFY(fixture.gate.closeAdmissions());
    QVERIFY(!fixture.albums.save(fixture.album).isOk());
    fixture.gate.reopen();

    fixture.album.sourceUrl.clear();
    QVERIFY(!fixture.albums.save(fixture.album).isOk());
    QVERIFY(!fixture.albums.isSaved(QString()));
}

QTEST_GUILESS_MAIN(SavedAlbumsTest)
#include "tst_saved_albums.moc"
