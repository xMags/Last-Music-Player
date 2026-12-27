#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTest>

#include "core/remote/TrackJson.h"

namespace track_json = lmp::core::remote::track_json;
using lmp::core::Track;

namespace {

QJsonObject object(const QByteArray& json)
{
    return QJsonDocument::fromJson(json).object();
}

Track accountSong()
{
    Track track;
    track.remoteId = QStringLiteral("track-a");
    track.title = QStringLiteral("Track A");
    track.artist = QStringLiteral("Artist A");
    track.sourceKind = QStringLiteral("remote");
    track.origin = QStringLiteral("account");
    track.sourceUrl = QStringLiteral("https://music.example.test/tracks/track-a");
    track.artworkUrl = QStringLiteral("https://images.example.test/a.jpg");
    track.durationSeconds = 61;
    return track;
}

} // namespace

// The account service's song and playlist request bodies.
class RemoteTrackJsonTest : public QObject {
    Q_OBJECT

private slots:
    void accountCompatibility();
    void accountTrackProvider();
    void playlistBodies();
};

void RemoteTrackJsonTest::accountCompatibility()
{
    QVERIFY(track_json::isCompatibleAccountRemoteTrack(accountSong()));
    Track noId = accountSong();
    noId.remoteId.clear();
    QVERIFY(!track_json::isCompatibleAccountRemoteTrack(noId));
    QVERIFY(track_json::isCompatibleAccountRemoteTrack(noId, false));
    Track local = accountSong();
    local.sourceKind = QStringLiteral("local");
    QVERIFY(!track_json::isCompatibleAccountRemoteTrack(local));
    Track signedAddress = accountSong();
    signedAddress.sourceUrl = QStringLiteral("https://music.example.test/t?expires=1");
    QVERIFY(!track_json::isCompatibleAccountRemoteTrack(signedAddress));
    QVERIFY(track_json::accountTrackJson(signedAddress).isEmpty());
}

void RemoteTrackJsonTest::accountTrackProvider()
{
    // An account row's origin is not a source tag.
    QJsonObject json = object(track_json::accountTrackJson(accountSong()));
    QCOMPARE(json.value(QLatin1StringView("id")).toString(), QStringLiteral("track-a"));
    QCOMPARE(json.value(QLatin1StringView("provider")).toString(), QString());
    QCOMPARE(json.value(QLatin1StringView("durationSec")).toDouble(), 61.0);

    Track tagged = accountSong();
    tagged.sourceTag = QStringLiteral("source-b");
    QCOMPARE(object(track_json::accountTrackJson(tagged)).value(QLatin1StringView("provider")).toString(),
             QStringLiteral("source-b"));
    Track fromProvider = accountSong();
    fromProvider.origin = QStringLiteral("source-c");
    QCOMPARE(object(track_json::accountTrackJson(fromProvider)).value(QLatin1StringView("provider")).toString(),
             QStringLiteral("source-c"));
}

void RemoteTrackJsonTest::playlistBodies()
{
    QCOMPARE(track_json::accountPlaylistJson(QStringLiteral("  Mix  ")), QByteArray("{\"name\":\"Mix\"}"));
    QVERIFY(track_json::accountPlaylistJson(QStringLiteral("   ")).isEmpty());
    QCOMPARE(track_json::accountPlaylistImportJson(QStringLiteral(" https://music.example.test/p/1 ")),
             QByteArray("{\"sourceUrl\":\"https://music.example.test/p/1\"}"));
    QVERIFY(track_json::accountPlaylistImportJson(QStringLiteral("ftp://x")).isEmpty());

    Track local = accountSong();
    local.sourceKind = QStringLiteral("local");
    const QJsonObject update =
        object(track_json::accountPlaylistUpdateJson(QStringLiteral(" Mix "), {accountSong(), local}));
    QCOMPARE(update.value(QLatin1StringView("name")).toString(), QStringLiteral("Mix"));
    QCOMPARE(update.value(QLatin1StringView("tracks")).toArray().size(), 1);
}

QTEST_GUILESS_MAIN(RemoteTrackJsonTest)
#include "tst_remote_track_json.moc"
