#include <QObject>
#include <QString>
#include <QTest>

#include "core/model/TrackKeys.h"

namespace keys = lmp::core::track_keys;
using lmp::core::mode::SourceMode;
using lmp::core::Track;

namespace {

Track localSong()
{
    Track track;
    track.title = QStringLiteral("Song");
    track.artist = QStringLiteral("Artist");
    track.filePath = QStringLiteral("C:/Music/Song.MP3");
    track.sourceKind = QStringLiteral("local");
    return track;
}

Track remoteSong()
{
    Track track;
    track.title = QStringLiteral("Song");
    track.sourceKind = QStringLiteral("Remote");
    track.origin = QStringLiteral("Source-A");
    track.sourceUrl = QStringLiteral("https://music.example.test/t/1");
    return track;
}

keys::DownloadScope scope(SourceMode mode)
{
    return {mode, QStringLiteral("owner-a")};
}

} // namespace

// Download keys, with fixed expected text: they must match what earlier
// versions wrote.
class TrackKeysTest : public QObject {
    Q_OBJECT

private slots:
    void downloadKeys();
    void earlierDownloadKeysStillMatch();
    void aDownloadIsFoundWhicheverSourceItCameFrom();
};

void TrackKeysTest::downloadKeys()
{
    QCOMPARE(keys::downloadStableKey(scope(SourceMode::LocalOnly), localSong()), QStringLiteral("local|c:/music/song.mp3"));
    QCOMPARE(keys::downloadStableKey(scope(SourceMode::Account), localSong()), QStringLiteral("local|c:/music/song.mp3"));
    QVERIFY(keys::downloadStableKey(scope(SourceMode::LocalOnly), remoteSong()).isEmpty());
    QCOMPARE(keys::downloadStableKey(scope(SourceMode::Account), remoteSong()),
             QStringLiteral("download|Account:owner-a\nremote|source-a|https://music.example.test/t/1"));
    // One scope for every addon: a download outlives the addon it came from.
    QCOMPARE(keys::downloadStableKey(scope(SourceMode::Addons), remoteSong()),
             QStringLiteral("download|Addons\nremote|source-a|https://music.example.test/t/1"));

    // No path and no address: the history key stands in, as before.
    Track bare = remoteSong();
    bare.sourceUrl.clear();
    bare.artist = QStringLiteral("The  Artist!");
    QCOMPARE(keys::downloadStableKey(scope(SourceMode::Account), bare),
             QStringLiteral("download|Account:owner-a\nremote|song|the artist"));
    // A song with nothing at all still has the local history key.
    QCOMPARE(keys::downloadStableKey(scope(SourceMode::Account), Track()), QStringLiteral("local|||"));
}

void TrackKeysTest::earlierDownloadKeysStillMatch()
{
    // No account known yet: no key to keep a download under.
    QVERIFY(keys::downloadStableKey({.mode = SourceMode::Account}, remoteSong()).isEmpty());

    const QString song = QStringLiteral("\nremote|source-a|https://music.example.test/t/1");
    const QString earlierAccount = QStringLiteral("download|Account:3:7") + song;
    const QString todayAccount = QStringLiteral("download|Account:owner-a") + song;
    const QString withApiKey = QStringLiteral("download|ApiKey:p1:3") + song;
    // The same song matches across the two forms, within its mode.
    QCOMPARE(keys::downloadMatchKey(earlierAccount), keys::downloadMatchKey(todayAccount));
    QVERIFY(keys::downloadMatchKey(withApiKey) != keys::downloadMatchKey(todayAccount));
    // A song on this PC is its own key.
    QCOMPARE(keys::downloadMatchKey(QStringLiteral("local|c:/music/song.mp3")), QStringLiteral("local|c:/music/song.mp3"));

    // Running: today's keys by account; earlier ones (no account named) by mode.
    const QString scopeA = QStringLiteral("download|Account:owner-a\n");
    QVERIFY(keys::downloadInScope(todayAccount, scopeA));
    QVERIFY(!keys::downloadInScope(QStringLiteral("download|Account:owner-b") + song, scopeA));
    QVERIFY(keys::downloadInScope(earlierAccount, scopeA));
    // No source runs what an API key started any more.
    QVERIFY(!keys::downloadInScope(withApiKey, scopeA));
    QVERIFY(!keys::downloadInScope(withApiKey, QStringLiteral("download|Addons\n")));
    QVERIFY(!keys::downloadInScope(todayAccount, QString()));
}

void TrackKeysTest::aDownloadIsFoundWhicheverSourceItCameFrom()
{
    const QStringList all = keys::downloadKeysOfEverySource(QStringLiteral("owner-a"), remoteSong());
    QCOMPARE(all.size(), 3);
    // The keys the song was downloaded under.
    QCOMPARE(all.at(0), keys::downloadStableKey(scope(SourceMode::Account), remoteSong()));
    QCOMPARE(all.at(1), keys::downloadStableKey(scope(SourceMode::Addons), remoteSong()));
    // With an API key: whichever server it was, in both forms versions wrote.
    const QString song = QStringLiteral("\nremote|source-a|https://music.example.test/t/1");
    for (const char* server : {"p1", "p2", "p1:3"}) {
        const QString stored = QStringLiteral("download|ApiKey:") + QLatin1StringView(server) + song;
        QCOMPARE(keys::downloadMatchKey(all.at(2)), keys::downloadMatchKey(stored));
    }

    // No account known: only the sources that need none.
    QCOMPARE(keys::downloadKeysOfEverySource(QString(), remoteSong()), all.mid(1));
}

QTEST_GUILESS_MAIN(TrackKeysTest)
#include "tst_track_keys.moc"
