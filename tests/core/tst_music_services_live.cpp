#include "core/account/AccountClient.h"
#include "core/net/HttpClient.h"
#include "core/playback/AudioQuality.h"
#include "core/net/IHttpTransport.h"
#include "core/downloads/HttpDownloadFetcher.h"
#include "core/remote/MediaAddresses.h"
#include "platform/windows/WindowsAudioPlayer.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QTest>
#include <QUrl>

#include <windows.h>
#include <objbase.h>

using namespace lmp::core;
using account::AccountClient;
using account::AccountLibraryTrack;
using account::AccountPlaylist;
using account::AccountServer;
using account::AccountServerAddress;
using account::AccountServerKind;
using account::ParsedAccountLibrary;

namespace {

// Remembers every address asked.
class RecordingTransport final : public net::IHttpTransport {
public:
    QFuture<Result<net::HttpResponse>> send(const net::HttpRequest& request) override
    {
        asked.append(request.url);
        return m_http.send(request);
    }

    QList<QUrl> asked;

private:
    net::HttpClient m_http;
};

template <typename T>
[[nodiscard]] Result<T> resultOf(const QFuture<Result<T>>& future)
{
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); }, 60'000)) {
        return Failure::of(FailureKind::Unknown, QStringLiteral("no answer"));
    }
    return future.result();
}

[[nodiscard]] QByteArray songBody(const AccountLibraryTrack& song)
{
    return QJsonDocument(QJsonObject{{QStringLiteral("id"), song.track.id},
                                     {QStringLiteral("title"), song.track.title},
                                     {QStringLiteral("sourceUrl"), song.track.sourceUrl}})
        .toJson(QJsonDocument::Compact);
}

[[nodiscard]] QJsonObject songObject(const AccountLibraryTrack& song)
{
    return QJsonDocument::fromJson(songBody(song)).object();
}

} // namespace

// Everything the app asks of an account, against real servers on this PC.
// Each server is named by a variable, "<address>|<name>|<password>", or
// "<address>||<API key>", and
// skipped without it. The servers' playlists, likes and plays are changed:
// use ones made for testing.
class TstMusicServicesLive : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void everySongSaysWhatItHolds_data() { accountLife_data(); }
    void everySongSaysWhatItHolds();
    void everySongPlaysAndMoves_data() { accountLife_data(); }
    void everySongPlaysAndMoves();
    void aStoppedDownloadGoesOn_data() { accountLife_data(); }
    void aStoppedDownloadGoesOn();
    void aMarkFollowsEveryChange_data() { accountLife_data(); }
    void aMarkFollowsEveryChange();
    void accountLife_data();
    void accountLife();
};

void TstMusicServicesLive::accountLife_data()
{
    QTest::addColumn<AccountServerKind>("kind");
    QTest::addColumn<QByteArray>("variable");
    QTest::addColumn<bool>("canClearHistory");

    QTest::newRow("Jellyfin") << AccountServerKind::Jellyfin << QByteArray("LMP_TEST_JELLYFIN") << true;
    QTest::newRow("Emby") << AccountServerKind::Emby << QByteArray("LMP_TEST_EMBY") << true;
    QTest::newRow("Subsonic") << AccountServerKind::Subsonic << QByteArray("LMP_TEST_SUBSONIC") << false;
}

// The player needs the thread's Windows runtime, as the app starts it.
void TstMusicServicesLive::initTestCase()
{
    QVERIFY(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
}

// Only reads. The quality shown for a song depends on it.
void TstMusicServicesLive::everySongSaysWhatItHolds()
{
    QFETCH(AccountServerKind, kind);
    QFETCH(QByteArray, variable);
    const QStringList given = qEnvironmentVariable(variable.constData()).split(QLatin1Char('|'));
    if (given.size() != 3) {
        QSKIP("No server to test against.");
    }
    net::HttpClient http;
    AccountClient client(http, PrivateConfig{});
    const Result<AccountServer> server = resultOf(client.describeServer({.origin = given[0], .path = {}, .kind = kind}));
    QVERIFY(server);
    client.setServer(server.value());
    const Result<QString> session = resultOf(client.signInWithPassword(given[1], given[2]));
    QVERIFY(session);
    const Result<ParsedAccountLibrary> library = resultOf(client.fetchLibrary(session.value()));
    QVERIFY(library);

    QMap<QString, int> counts;
    for (const AccountLibraryTrack& song : library.value().tracks) {
        const auto answer = resultOf(client.resolve(session.value(), song.track.sourceUrl));
        QVERIFY(answer);
        const auto format = remote::parseResolvedStream(answer.value()).format;
        QVERIFY2(format, qPrintable(song.track.title));
        ++counts[audioFormatSummary(*format)];
    }
    for (const auto& [summary, count] : counts.asKeyValueRange()) {
        qInfo().noquote() << count << summary;
    }
}

// Each file as the Windows player opens it, without sound.
void TstMusicServicesLive::everySongPlaysAndMoves()
{
    QFETCH(AccountServerKind, kind);
    QFETCH(QByteArray, variable);
    const QStringList given = qEnvironmentVariable(variable.constData()).split(QLatin1Char('|'));
    if (given.size() != 3) {
        QSKIP("No server to test against.");
    }
    net::HttpClient http;
    AccountClient client(http, PrivateConfig{});
    const Result<AccountServer> server = resultOf(client.describeServer({.origin = given[0], .path = {}, .kind = kind}));
    QVERIFY(server);
    client.setServer(server.value());
    const Result<QString> session = resultOf(client.signInWithPassword(given[1], given[2]));
    QVERIFY(session);
    const Result<ParsedAccountLibrary> library = resultOf(client.fetchLibrary(session.value()));
    QVERIFY(library);

    using State = lmp::platform::IAudioPlayer::State;
    lmp::platform::windows::WindowsAudioPlayer player;
    player.setVolume(0);
    double position = 0;
    connect(&player, &lmp::platform::IAudioPlayer::positionChanged, this,
            [&position](quint64, double seconds) { position = seconds; });
    for (const AccountLibraryTrack& song : library.value().tracks) {
        const auto answer = resultOf(client.resolve(session.value(), song.track.sourceUrl));
        QVERIFY(answer);
        const QUrl address(remote::parseResolvedStream(answer.value()).streamUrl, QUrl::StrictMode);
        position = 0;
        const quint64 load = player.open(address, true, 0);
        QVERIFY(load != 0);
        QTRY_VERIFY2_WITH_TIMEOUT(player.state() == State::Playing && position > 0.2, qPrintable(song.track.title), 15000);
        player.seek(20);
        QTRY_VERIFY2_WITH_TIMEOUT(position > 20.1 && position < 25, qPrintable(song.track.title), 8000);
    }
    player.stop();
}

// The same mark while nothing happens, a new one for each like, play and playlist.
void TstMusicServicesLive::aMarkFollowsEveryChange()
{
    QFETCH(AccountServerKind, kind);
    QFETCH(QByteArray, variable);
    const QStringList given = qEnvironmentVariable(variable.constData()).split(QLatin1Char('|'));
    if (given.size() != 3) {
        QSKIP("No server to test against.");
    }
    net::HttpClient http;
    AccountClient client(http, PrivateConfig{});
    const Result<AccountServer> server = resultOf(client.describeServer({.origin = given[0], .path = {}, .kind = kind}));
    QVERIFY(server);
    client.setServer(server.value());
    const Result<QString> session = resultOf(client.signInWithPassword(given[1], given[2]));
    QVERIFY(session);
    const QString bearer = session.value();

    const auto read = [&client, &bearer](const QString& mark) {
        return resultOf(client.fetchLibrary(bearer, mark)).value();
    };
    QString mark = read(QString()).mark;
    QVERIFY(!mark.isEmpty());
    QVERIFY(read(mark).unchanged);
    const auto isNoticed = [&read, &mark]() {
        QTest::qWait(1500);
        const ParsedAccountLibrary now = read(mark);
        mark = now.mark;
        return !now.unchanged && read(mark).unchanged;
    };

    const AccountLibraryTrack song = read(QString()).tracks.last();
    QVERIFY(resultOf(client.setLiked(bearer, songBody(song), !song.liked, song.track.id)));
    QVERIFY(isNoticed());
    QVERIFY(resultOf(client.setLiked(bearer, songBody(song), song.liked, song.track.id)));
    QVERIFY(isNoticed());

    const QJsonArray events{QJsonObject{{QStringLiteral("eventId"), QStringLiteral("one")},
                                        {QStringLiteral("track"), songObject(song)},
                                        {QStringLiteral("positionSec"), 5}}};
    const QByteArray batch = QJsonDocument(QJsonObject{{QStringLiteral("events"), events}}).toJson();
    QVERIFY(resultOf(client.postHistoryBatch(bearer, batch, {QStringLiteral("one")})));
    QVERIFY(isNoticed());

    const QByteArray list = QJsonDocument(QJsonObject{{QStringLiteral("name"), QStringLiteral("Mark")},
                                                      {QStringLiteral("tracks"), QJsonArray{songObject(song)}}})
                                .toJson();
    const Result<AccountPlaylist> playlist = resultOf(client.createPlaylist(bearer, list));
    QVERIFY(playlist);
    QVERIFY(isNoticed());
    QVERIFY(resultOf(client.deletePlaylist(bearer, playlist.value().id)));
    QVERIFY(isNoticed());
}

// A download stopped halfway ends up the same as one in a single go.
void TstMusicServicesLive::aStoppedDownloadGoesOn()
{
    QFETCH(AccountServerKind, kind);
    QFETCH(QByteArray, variable);
    const QStringList given = qEnvironmentVariable(variable.constData()).split(QLatin1Char('|'));
    if (given.size() != 3) {
        QSKIP("No server to test against.");
    }
    net::HttpClient http;
    AccountClient client(http, PrivateConfig{});
    const Result<AccountServer> server = resultOf(client.describeServer({.origin = given[0], .path = {}, .kind = kind}));
    QVERIFY(server);
    client.setServer(server.value());
    const Result<QString> session = resultOf(client.signInWithPassword(given[1], given[2]));
    QVERIFY(session);
    const Result<ParsedAccountLibrary> library = resultOf(client.fetchLibrary(session.value()));
    QVERIFY(library);

    QTemporaryDir folder;
    HttpDownloadFetcher fetcher;
    const auto fetch = [&fetcher](const QUrl& url, const QString& path, quint64 offset, const QString& validator,
                                  quint64 stopAt, QString& seenValidator) {
        quint64 written = 0;
        return resultOf(fetcher.fetch(
            url, path, offset, validator, [&written, stopAt]() { return stopAt > 0 && written >= stopAt; },
            [&written](std::uint64_t bytes, std::uint64_t) { written = bytes; },
            [&seenValidator](const QString& named) { seenValidator = named; }));
    };
    const auto contentOf = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    int resumed = 0;
    for (const AccountLibraryTrack& song : library.value().tracks) {
        const auto answer = resultOf(client.resolve(session.value(), song.track.sourceUrl));
        QVERIFY(answer);
        const QUrl address(remote::parseResolvedStream(answer.value()).streamUrl, QUrl::StrictMode);
        QString validator;
        const QString whole = folder.filePath(QStringLiteral("whole"));
        QFile::remove(whole);
        QVERIFY(fetch(address, whole, 0, QString(), 0, validator));
        QVERIFY(QFileInfo(whole).size() > 1000);

        const QString parts = folder.filePath(QStringLiteral("parts"));
        QFile::remove(parts);
        const auto first = fetch(address, parts, 0, QString(), 1, validator);
        QVERIFY(first);
        if (!first.value().stopped) {
            continue;
        }
        const auto rest = fetch(address, parts, static_cast<quint64>(QFileInfo(parts).size()), validator, 0, validator);
        QVERIFY2(rest, qPrintable(song.track.title));
        resumed += rest.value().appended ? 1 : 0;
        // A converted song is made anew each time, so only its size is alike.
        if (rest.value().appended) {
            QCOMPARE(contentOf(parts), contentOf(whole));
        }
    }
    QVERIFY(resumed > 0);
}

void TstMusicServicesLive::accountLife()
{
    QFETCH(AccountServerKind, kind);
    QFETCH(QByteArray, variable);
    QFETCH(bool, canClearHistory);
    const QStringList given = qEnvironmentVariable(variable.constData()).split(QLatin1Char('|'));
    if (given.size() != 3) {
        QSKIP("No server to test against.");
    }

    RecordingTransport transport;
    AccountClient client(transport, PrivateConfig{});
    QVERIFY(!client.isConfigured());

    const Result<AccountServer> server = resultOf(client.describeServer({.origin = given[0], .path = {}, .kind = kind}));
    QVERIFY2(server, qPrintable(server ? QString() : server.failure().detail));
    QCOMPARE(server.value().kind, kind);
    client.setServer(server.value());
    QVERIFY(client.isConfigured());

    const Result<QString> refused = resultOf(client.signInWithPassword(given[1], QStringLiteral("wrong")));
    QVERIFY(!refused);
    QCOMPARE(refused.failure().httpStatus, 401);

    const Result<QString> session = resultOf(client.signInWithPassword(given[1], given[2]));
    QVERIFY2(session, qPrintable(session ? QString() : session.failure().detail));
    const QString bearer = session.value();
    const auto profile = resultOf(client.fetchProfile(bearer));
    QVERIFY(profile);
    // With a key the server says whose it is.
    QVERIFY(!profile.value().displayName.isEmpty());
    QVERIFY(given[1].isEmpty() || profile.value().displayName == given[1]);

    const auto libraryNow = [&client, &bearer]() {
        const Result<ParsedAccountLibrary> library = resultOf(client.fetchLibrary(bearer));
        return library ? library.value() : ParsedAccountLibrary{};
    };
    ParsedAccountLibrary library = libraryNow();
    QVERIFY(library.valid);
    QVERIFY(library.tracks.size() > 3);

    // Every song plays from its own address, and its cover opens.
    for (const AccountLibraryTrack& song : std::as_const(library.tracks)) {
        const auto answer = resultOf(client.resolve(bearer, song.track.sourceUrl));
        QVERIFY2(answer, qPrintable(song.track.title));
        const remote::ResolvedStream stream = remote::parseResolvedStream(answer.value());
        const account::AccountMediaTrust trust = client.mediaTrust();
        QVERIFY(account::isDirectFileUrl(stream.streamUrl, trust.directFiles, trust.httpRule));
        net::HttpRequest listen;
        listen.url = QUrl(stream.streamUrl, QUrl::StrictMode);
        listen.timeout = std::chrono::seconds(30);
        listen.maxResponseBytes = 200LL * 1024 * 1024;
        const auto audio = resultOf(transport.send(listen));
        QVERIFY2(audio, qPrintable(song.track.title));
        QVERIFY(audio.value().header("Content-Type").startsWith("audio/")
                || audio.value().header("Content-Type").startsWith("video/"));
        if (!song.track.artworkUrl.isEmpty()) {
            const auto picture = resultOf(client.coverArt(bearer, song.track.artworkUrl));
            QVERIFY2(picture && picture.value().size() > 100, qPrintable(song.track.title));
        }
    }

    const AccountLibraryTrack song = library.tracks.at(1);
    const auto songNow = [&libraryNow, id = song.track.id]() {
        const ParsedAccountLibrary fresh = libraryNow();
        for (const AccountLibraryTrack& entry : fresh.tracks) {
            if (entry.track.id == id) {
                return entry;
            }
        }
        return AccountLibraryTrack{};
    };
    QVERIFY(resultOf(client.setLiked(bearer, songBody(song), true, QString())));
    QVERIFY(songNow().liked);
    QVERIFY(resultOf(client.setLiked(bearer, QByteArray(), false, song.track.id)));
    QVERIFY(!songNow().liked);

    const QString playedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    QJsonObject foreign{{QStringLiteral("sourceUrl"), QStringLiteral("https://example.com/song")}};
    const QJsonArray events{
        QJsonObject{{QStringLiteral("eventId"), QStringLiteral("one")}, {QStringLiteral("track"), songObject(song)},
                    {QStringLiteral("playedAt"), playedAt}, {QStringLiteral("positionSec"), 3}},
        QJsonObject{{QStringLiteral("eventId"), QStringLiteral("two")}, {QStringLiteral("track"), foreign},
                    {QStringLiteral("playedAt"), playedAt}}};
    const QByteArray batch = QJsonDocument(QJsonObject{{QStringLiteral("events"), events}}).toJson();
    const qint64 playsBefore = songNow().playCount;
    const auto accepted =
        resultOf(client.postHistoryBatch(bearer, batch, {QStringLiteral("one"), QStringLiteral("two")}));
    QVERIFY(accepted);
    QCOMPARE(accepted.value().size(), 2);
    QCOMPARE(songNow().playCount, playsBefore + 1);
    QCOMPARE(bool(resultOf(client.clearHistory(bearer))), canClearHistory);
    QCOMPARE(songNow().playCount, canClearHistory ? 0 : playsBefore + 1);

    const auto playlistNow = [&libraryNow](const QString& id) {
        const ParsedAccountLibrary fresh = libraryNow();
        for (const account::AccountPlaylist& playlist : fresh.playlists) {
            if (playlist.id == id) {
                return playlist;
            }
        }
        return account::AccountPlaylist{};
    };
    const QJsonArray firstTwo{songObject(library.tracks.at(0)), songObject(library.tracks.at(1))};
    const QJsonObject newPlaylist{{QStringLiteral("name"), QStringLiteral("Rain & sun")},
                                  {QStringLiteral("tracks"), firstTwo}};
    const auto created = resultOf(client.createPlaylist(bearer, QJsonDocument(newPlaylist).toJson()));
    QVERIFY(created);
    const QString playlist = created.value().id;
    QCOMPARE(playlistNow(playlist).name, QStringLiteral("Rain & sun"));
    QCOMPARE(playlistNow(playlist).trackIds, QStringList({library.tracks.at(0).track.id, library.tracks.at(1).track.id}));
    QVERIFY(resultOf(client.addPlaylistTrack(bearer, playlist, songBody(library.tracks.at(2)))));
    QVERIFY(resultOf(client.addPlaylistTrack(bearer, playlist, songBody(library.tracks.at(2)))));
    QCOMPARE(playlistNow(playlist).trackIds.size(), 3);
    QVERIFY(resultOf(client.removePlaylistTrack(bearer, playlist, library.tracks.at(0).track.id)));
    QCOMPARE(playlistNow(playlist).trackIds, QStringList({library.tracks.at(1).track.id, library.tracks.at(2).track.id}));
    const QJsonObject reordered{{QStringLiteral("name"), QStringLiteral("Árbol")},
                                {QStringLiteral("tracks"), QJsonArray{songObject(library.tracks.at(2)), songObject(library.tracks.at(0))}}};
    QVERIFY(resultOf(client.updatePlaylist(bearer, playlist, QJsonDocument(reordered).toJson())));
    QCOMPARE(playlistNow(playlist).name, QStringLiteral("Árbol"));
    QCOMPARE(playlistNow(playlist).trackIds, QStringList({library.tracks.at(2).track.id, library.tracks.at(0).track.id}));
    const QJsonObject emptied{{QStringLiteral("tracks"), QJsonArray()}};
    QVERIFY(resultOf(client.updatePlaylist(bearer, playlist, QJsonDocument(emptied).toJson())));
    QCOMPARE(playlistNow(playlist).trackIds.size(), 0);
    QVERIFY(resultOf(client.deletePlaylist(bearer, playlist)));
    QCOMPARE(playlistNow(playlist).id, QString());

    const auto related = resultOf(client.related(bearer, song.track.sourceUrl));
    QVERIFY(related);
    QVERIFY(!QJsonDocument::fromJson(related.value()).object().value(QStringLiteral("results")).toArray().isEmpty());

    int withTimedLyrics = 0;
    for (const AccountLibraryTrack& entry : std::as_const(library.tracks)) {
        account::AccountCall call;
        call.pathAndQuery = QStringLiteral("/v1/music/lyrics?sourceUrl=")
            + QString::fromLatin1(QUrl::toPercentEncoding(entry.track.sourceUrl));
        call.bearerSession = bearer;
        const auto lyrics = resultOf(client.send(call));
        QVERIFY(lyrics);
        const QJsonObject found = QJsonDocument::fromJson(lyrics.value().body).object();
        withTimedLyrics += found.value(QStringLiteral("synced")).toArray().isEmpty() ? 0 : 1;
    }
    QVERIFY(withTimedLyrics > 0);

    QVERIFY(resultOf(client.logout(bearer)));
    for (const QUrl& address : std::as_const(transport.asked)) {
        QCOMPARE(address.host(), QUrl(given[0]).host());
    }
}

QTEST_GUILESS_MAIN(TstMusicServicesLive)
#include "tst_music_services_live.moc"
