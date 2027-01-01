#include "FakeHttpTransport.h"
#include "core/account/AccountClient.h"
#include "core/account/AccountUrlPolicy.h"
#include "core/account/services/EmbyService.h"
#include "core/account/services/ServiceAnswers.h"
#include "core/account/services/ServiceLinks.h"
#include "core/async/Coroutine.h"
#include "core/net/ArtworkUrl.h"
#include "core/remote/MediaAddresses.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QTest>
#include <QUrlQuery>
#include <QtEndian>

#include <memory>

using namespace lmp::core;
using account::AccountClient;
using account::AccountLibraryTrack;
using account::AccountServer;
using account::AccountServerKind;
using account::LoopbackHttp;
using account::ParsedAccountLibrary;
using account::services::coverIdFrom;
using account::services::coverLink;
using account::services::songIdFrom;
using account::services::songLink;
using lmp::test::FakeHttpTransport;

namespace {

const QString Address = QStringLiteral("https://music.example.com/home");

[[nodiscard]] AccountServer serverOf(AccountServerKind kind)
{
    AccountServer server;
    server.kind = kind;
    server.origin = QStringLiteral("https://music.example.com");
    server.path = QStringLiteral("/home");
    server.name = QStringLiteral("Home");
    server.passwordSignIn = true;
    server.features = {account::features::Lyrics, account::features::DirectFiles};
    return server;
}

[[nodiscard]] QByteArray json(const QJsonObject& object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

// One part of an MP4 file: its size, its name and what is in it.
[[nodiscard]] QByteArray mp4Part(const QByteArray& name, const QByteArray& inside)
{
    QByteArray size(4, '\0');
    qToBigEndian(static_cast<quint32>(inside.size() + 8), size.data());
    return size + name + inside;
}

// The part of an MP4 file that says what it holds.
[[nodiscard]] QByteArray mp4Description(const QByteArray& kind, char depth)
{
    QByteArray details(28, '\0');
    details[9] = depth;
    qToBigEndian(static_cast<quint32>(96000), details.data() + 24);
    const QByteArray entry = mp4Part(kind, QByteArray(28, '\0') + mp4Part("alac", details));
    return mp4Part("moov", mp4Part("stsd", QByteArray(8, '\0') + entry));
}

// A Subsonic server's answer.
[[nodiscard]] FakeHttpTransport::Outcome subsonic(QJsonObject inside)
{
    inside.insert(QStringLiteral("status"), QStringLiteral("ok"));
    inside.insert(QStringLiteral("version"), QStringLiteral("1.16.1"));
    return FakeHttpTransport::ok(json({{QStringLiteral("subsonic-response"), inside}}));
}

[[nodiscard]] FakeHttpTransport::Outcome subsonicError(int code)
{
    const QJsonObject error{{QStringLiteral("code"), code}};
    return FakeHttpTransport::ok(json({{QStringLiteral("subsonic-response"),
                                        QJsonObject{{QStringLiteral("status"), QStringLiteral("failed")},
                                                    {QStringLiteral("version"), QStringLiteral("1.16.1")},
                                                    {QStringLiteral("error"), error}}}}));
}

[[nodiscard]] QString rest(const char* view)
{
    return QStringLiteral("/home/rest/%1.view").arg(QLatin1StringView(view));
}

[[nodiscard]] QJsonArray subsonicSongs(int from, int count)
{
    QJsonArray songs;
    for (int number = from; number < from + count; ++number) {
        songs.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("song %1").arg(number)},
                                 {QStringLiteral("title"), QStringLiteral("Title %1").arg(number)}});
    }
    return songs;
}

[[nodiscard]] FakeHttpTransport::Outcome foundSongs(const QJsonArray& songs)
{
    return subsonic({{QStringLiteral("searchResult3"), QJsonObject{{QStringLiteral("song"), songs}}}});
}

template <typename T>
[[nodiscard]] Result<T> resultOf(const QFuture<Result<T>>& future)
{
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); }, 5000) || future.isCanceled()) {
        return Failure::of(FailureKind::Unknown, QStringLiteral("no answer"));
    }
    return future.result();
}

[[nodiscard]] QString queryValue(const net::HttpRequest& request, const QString& name)
{
    return QUrlQuery(request.url).queryItemValue(name, QUrl::FullyDecoded);
}

struct Rig {
    explicit Rig(AccountServerKind kind)
        : client(transport, PrivateConfig{})
    {
        client.setServer(serverOf(kind));
    }

    FakeHttpTransport transport;
    AccountClient client;
    QString bearer = account::services::packSession({{QStringLiteral("user"), QStringLiteral("ada")},
                                                     {QStringLiteral("token"), QStringLiteral("secret")},
                                                     {QStringLiteral("salt"), QStringLiteral("grain")},
                                                     {QStringLiteral("device"), QStringLiteral("pc")}});
};

QFuture<Result<int>> doubled(QFuture<int> number, std::shared_ptr<int> held)
{
    const int value = co_await number;
    co_return value * 2 + *held;
}

} // namespace

class TstMusicServices : public QObject {
    Q_OBJECT

private slots:
    void aWaitingFunctionRunsOnOrIsDropped();
    void linksAreReadBackOnlyForTheirOwnServer();
    void songAddressesStayOnTheServer_data();
    void songAddressesStayOnTheServer();
    void aChosenServiceIsStored();
    void subsonicSignInKeepsNoPassword();
    void subsonicFailuresSayWhatHappened_data();
    void subsonicFailuresSayWhatHappened();
    void subsonicLibraryComesInPages();
    void olderSubsonicServersAreReadAlbumByAlbum();
    void anUnchangedSubsonicLibraryIsNotReadAgain();
    void aScanningSubsonicServerGivesNoMark();
    void anUnchangedJellyfinLibraryIsNotReadAgain();
    void anUnexplainedSongIsReadForItsKind_data();
    void anUnexplainedSongIsReadForItsKind();
    void subsonicPlaylistIsEmptiedFromTheEnd();
    void aNewPlaylistIsFoundWhenTheServerDoesNotNameIt();
    void playsToldAlreadyAreNotToldAgain();
    void jellyfinSongsAreReadAndConvertedWhenNeeded();
    void jellyfinSignInNamesADevice();
    void embyIsToldFromJellyfin();
    void embyPlaysNameTheirSession();
    void embyPlaylistsAreNeverEmptyInBetween();
    void embyLyricsAreSubtitles();
    void otherRequestsAskNobody();
};

void TstMusicServices::aWaitingFunctionRunsOnOrIsDropped()
{
    auto held = std::make_shared<int>(1);
    QPromise<int> number;
    number.start();
    const QFuture<Result<int>> finished = doubled(number.future(), held);
    QVERIFY(!finished.isFinished());
    QCOMPARE(held.use_count(), 2);
    number.addResult(4);
    number.finish();
    QCOMPARE(finished.result().value(), 9);
    QCOMPARE(held.use_count(), 1);

    auto dropped = std::make_unique<QPromise<int>>();
    dropped->start();
    const QFuture<Result<int>> never = doubled(dropped->future(), held);
    QCOMPARE(held.use_count(), 2);
    dropped.reset();
    QVERIFY(never.isCanceled());
    QCOMPARE(held.use_count(), 1);
}

void TstMusicServices::linksAreReadBackOnlyForTheirOwnServer()
{
    const AccountServer home = serverOf(AccountServerKind::Subsonic);
    AccountServer other = home;
    other.path.clear();
    const QString id = QStringLiteral("a/b c?ä");
    const QString link = songLink(home, id);
    QVERIFY(!link.contains(QStringLiteral("example")));
    QCOMPARE(songIdFrom(home, link), id);
    QCOMPARE(songIdFrom(other, link), QString());
    QCOMPARE(songIdFrom(home, QStringLiteral("https://example.com/songs/1")), QString());

    const QString cover = coverLink(QStringLiteral("al-7_66"));
    QCOMPARE(net::accountCoverLinkPath(cover), cover);
    QCOMPARE(coverIdFrom(cover), QStringLiteral("al-7_66"));
    QCOMPARE(coverLink(QString()), QString());
    QCOMPARE(coverLink(QString(301, QLatin1Char('a'))), QString());
    const QString longest = coverLink(QString(300, QLatin1Char('a')));
    QCOMPARE(net::accountCoverLinkPath(longest), longest);
}

void TstMusicServices::songAddressesStayOnTheServer_data()
{
    QTest::addColumn<QString>("url");
    QTest::addColumn<QString>("start");
    QTest::addColumn<bool>("plays");
    const QString start = Address + QStringLiteral("/Audio/");
    const QString near = QStringLiteral("http://192.168.1.5:8096/Audio/");

    QTest::newRow("song") << start + QStringLiteral("1/stream?ApiKey=k") << start << true;
    QTest::newRow("home network") << near + QStringLiteral("1/stream") << near << true;
    QTest::newRow("another place") << QStringLiteral("https://music.example.com/Audio/1") << start << false;
    QTest::newRow("another host") << QStringLiteral("https://example.net/home/Audio/1") << start << false;
    QTest::newRow("out of the folder") << start + QStringLiteral("../Users/1") << start << false;
    QTest::newRow("open http") << QStringLiteral("http://example.com/Audio/1") << QStringLiteral("http://example.com/Audio/")
                               << false;
    QTest::newRow("no service") << start << QString() << false;
}

void TstMusicServices::songAddressesStayOnTheServer()
{
    QFETCH(QString, url);
    QFETCH(QString, start);
    QFETCH(bool, plays);
    QCOMPARE(account::isDirectFileUrl(url, start, LoopbackHttp::LocalNetwork), plays);
}

void TstMusicServices::aChosenServiceIsStored()
{
    const AccountServer server = serverOf(AccountServerKind::Jellyfin);
    const QString stored = serializeAccountServer(server);
    QCOMPARE(account::deserializeAccountServer(stored), std::optional(server));

    QString unknown = stored;
    unknown.replace(QStringLiteral("jellyfin"), QStringLiteral("gramophone"));
    QVERIFY(!account::deserializeAccountServer(unknown));
}

void TstMusicServices::subsonicSignInKeepsNoPassword()
{
    Rig rig(AccountServerKind::Subsonic);
    rig.transport.script(rest("ping"), subsonic({}));
    const Result<QString> session = resultOf(rig.client.signInWithPassword(QStringLiteral("ada"), QStringLiteral("open sesame")));
    QVERIFY(session);
    const QJsonObject kept = account::services::unpackSession(session.value());
    QCOMPARE(kept.value(QStringLiteral("user")).toString(), QStringLiteral("ada"));
    QVERIFY(!json(kept).contains("sesame"));
    QVERIFY(!rig.transport.requests.first().url.toString().contains(QStringLiteral("sesame")));
    QCOMPARE(queryValue(rig.transport.requests.first(), QStringLiteral("t")).size(), 32);
    // A server turns away an app that names a newer protocol than its own.
    QCOMPARE(queryValue(rig.transport.requests.first(), QStringLiteral("v")), QStringLiteral("1.13.0"));

    // Without a name the password is an API key, and the server says whose.
    rig.transport.script(rest("tokenInfo"),
                         subsonic({{QStringLiteral("tokenInfo"), QJsonObject{{QStringLiteral("username"), QStringLiteral("ada")}}}}));
    const Result<QString> byKey = resultOf(rig.client.signInWithPassword(QString(), QStringLiteral("key+1")));
    QVERIFY(byKey);
    QCOMPARE(queryValue(rig.transport.requests.last(), QStringLiteral("apiKey")), QStringLiteral("key+1"));
    QVERIFY(!rig.transport.requests.last().url.query().contains(QStringLiteral("u=")));
}

void TstMusicServices::subsonicFailuresSayWhatHappened_data()
{
    QTest::addColumn<int>("code");
    QTest::addColumn<FailureKind>("kind");
    QTest::newRow("wrong password") << 40 << FailureKind::Unauthorized;
    QTest::newRow("wrong key") << 44 << FailureKind::Unauthorized;
    QTest::newRow("not allowed") << 50 << FailureKind::NotAvailable;
    QTest::newRow("gone") << 70 << FailureKind::NotFound;
    QTest::newRow("other") << 0 << FailureKind::Unknown;
}

void TstMusicServices::subsonicFailuresSayWhatHappened()
{
    QFETCH(int, code);
    QFETCH(FailureKind, kind);
    Rig rig(AccountServerKind::Subsonic);
    rig.transport.script(rest("ping"), subsonicError(code));
    const auto profile = resultOf(rig.client.fetchProfile(rig.bearer));
    QVERIFY(!profile);
    QCOMPARE(profile.failure().kind, kind);
}

void TstMusicServices::subsonicLibraryComesInPages()
{
    Rig rig(AccountServerKind::Subsonic);
    rig.transport.script(rest("search3"), foundSongs(subsonicSongs(0, 500)));
    rig.transport.script(rest("search3"), foundSongs(subsonicSongs(500, 2)));
    // One playlist, and one song in it, come without a list around them.
    rig.transport.script(rest("getPlaylists"),
                         subsonic({{QStringLiteral("playlists"),
                                    QJsonObject{{QStringLiteral("playlist"),
                                                 QJsonObject{{QStringLiteral("id"), 12},
                                                             {QStringLiteral("name"), QStringLiteral("Rain")}}}}}}));
    const QJsonArray entries{QJsonObject{{QStringLiteral("id"), QStringLiteral("song 501")}},
                             QJsonObject{{QStringLiteral("id"), QStringLiteral("unknown")}}};
    rig.transport.script(rest("getPlaylist"),
                         subsonic({{QStringLiteral("playlist"), QJsonObject{{QStringLiteral("entry"), entries}}}}));

    const Result<ParsedAccountLibrary> library = resultOf(rig.client.fetchLibrary(rig.bearer));
    QVERIFY(library);
    QCOMPARE(library.value().tracks.size(), 502);
    QCOMPARE(library.value().playlists.size(), 1);
    QCOMPARE(library.value().playlists.first().id, QStringLiteral("12"));
    QCOMPARE(library.value().playlists.first().trackIds, QStringList{QStringLiteral("song 501")});
    QCOMPARE(queryValue(rig.transport.requests.at(1), QStringLiteral("songOffset")), QStringLiteral("500"));
}

void TstMusicServices::olderSubsonicServersAreReadAlbumByAlbum()
{
    Rig rig(AccountServerKind::Subsonic);
    rig.transport.script(rest("search3"), foundSongs({}));
    rig.transport.script(rest("getAlbumList2"),
                         subsonic({{QStringLiteral("albumList2"),
                                    QJsonObject{{QStringLiteral("album"), QJsonObject{{QStringLiteral("id"), 3}}}}}}));
    rig.transport.script(rest("getAlbum"),
                         subsonic({{QStringLiteral("album"), QJsonObject{{QStringLiteral("song"), subsonicSongs(0, 2)}}}}));
    rig.transport.script(rest("getPlaylists"), subsonic({}));

    const Result<ParsedAccountLibrary> library = resultOf(rig.client.fetchLibrary(rig.bearer));
    QVERIFY(library);
    QVERIFY(library.value().valid);
    QCOMPARE(library.value().tracks.size(), 2);
}

void TstMusicServices::anUnchangedSubsonicLibraryIsNotReadAgain()
{
    Rig rig(AccountServerKind::Subsonic);
    const auto scriptMark = [&rig](const QString& likedSong) {
        rig.transport.script(rest("getScanStatus"),
                             subsonic({{QStringLiteral("scanStatus"),
                                        QJsonObject{{QStringLiteral("lastScan"), QStringLiteral("2027-01-01T07:00:00Z")},
                                                    {QStringLiteral("count"), 2}}}}));
        rig.transport.script(rest("getAlbumList2"), subsonic({}));
        rig.transport.script(rest("getStarred2"),
                             subsonic({{QStringLiteral("starred2"),
                                        QJsonObject{{QStringLiteral("song"),
                                                     QJsonObject{{QStringLiteral("id"), likedSong}}}}}}));
        rig.transport.script(rest("getPlaylists"), subsonic({}));
    };
    const auto scriptLibrary = [&rig]() {
        rig.transport.script(rest("search3"), foundSongs(subsonicSongs(0, 2)));
        rig.transport.script(rest("getPlaylists"), subsonic({}));
    };

    scriptMark(QStringLiteral("song 0"));
    scriptLibrary();
    const Result<ParsedAccountLibrary> first = resultOf(rig.client.fetchLibrary(rig.bearer, QString()));
    QVERIFY(first);
    QCOMPARE(first.value().tracks.size(), 2);
    QVERIFY(!first.value().mark.isEmpty());

    scriptMark(QStringLiteral("song 0"));
    const Result<ParsedAccountLibrary> same = resultOf(rig.client.fetchLibrary(rig.bearer, first.value().mark));
    QVERIFY(same);
    QVERIFY(same.value().unchanged);

    scriptMark(QStringLiteral("song 1"));
    scriptLibrary();
    const Result<ParsedAccountLibrary> liked = resultOf(rig.client.fetchLibrary(rig.bearer, first.value().mark));
    QVERIFY(liked);
    QVERIFY(!liked.value().unchanged);
    QCOMPARE(liked.value().tracks.size(), 2);
    QVERIFY(liked.value().mark != first.value().mark);
}

void TstMusicServices::aScanningSubsonicServerGivesNoMark()
{
    Rig rig(AccountServerKind::Subsonic);
    rig.transport.script(rest("getScanStatus"),
                         subsonic({{QStringLiteral("scanStatus"),
                                    QJsonObject{{QStringLiteral("lastScan"), QStringLiteral("2027-01-01T07:00:00Z")},
                                                {QStringLiteral("scanning"), true}}}}));
    rig.transport.script(rest("search3"), foundSongs(subsonicSongs(0, 2)));
    rig.transport.script(rest("getPlaylists"), subsonic({}));
    const Result<ParsedAccountLibrary> library = resultOf(rig.client.fetchLibrary(rig.bearer, QString()));
    QVERIFY(library);
    QCOMPARE(library.value().tracks.size(), 2);
    QVERIFY(library.value().mark.isEmpty());
}

void TstMusicServices::anUnchangedJellyfinLibraryIsNotReadAgain()
{
    Rig rig(AccountServerKind::Jellyfin);
    const QString items = QStringLiteral("/home/Items");
    const auto answerWith = [&rig, &items](const QJsonArray& songs, int total) {
        rig.transport.script(items, FakeHttpTransport::ok(json({{QStringLiteral("Items"), songs},
                                                                {QStringLiteral("TotalRecordCount"), total}})));
    };
    const QJsonArray song{QJsonObject{{QStringLiteral("Id"), QStringLiteral("a")}, {QStringLiteral("Name"), QStringLiteral("A")}}};
    const auto scriptMark = [&](const QString& time) {
        rig.transport.script(QStringLiteral("/home/GetUtcTime"),
                             FakeHttpTransport::ok(json({{QStringLiteral("ResponseTransmissionTime"), time}})));
        answerWith({}, 1);   // songs
        answerWith({}, 0);   // playlists
        answerWith(song, 1); // likes
        answerWith(song, 1); // the last play
    };

    scriptMark(QStringLiteral("2027-01-01T07:00:00.0000000Z"));
    answerWith(song, 1);
    answerWith({}, 0);
    const Result<ParsedAccountLibrary> first = resultOf(rig.client.fetchLibrary(rig.bearer, QString()));
    QVERIFY(first);
    QCOMPARE(first.value().tracks.size(), 1);
    const QString mark = first.value().mark;
    QVERIFY(!mark.isEmpty());

    scriptMark(QStringLiteral("2027-01-01T08:00:00.0000000Z"));
    answerWith({}, 0); // saved since
    const Result<ParsedAccountLibrary> same = resultOf(rig.client.fetchLibrary(rig.bearer, mark));
    QVERIFY(same);
    QVERIFY(same.value().unchanged);
    QCOMPARE(queryValue(rig.transport.requests.last(), QStringLiteral("minDateLastSaved")),
             QStringLiteral("2027-01-01T07:00:00.0000000Z"));

    scriptMark(QStringLiteral("2027-01-01T09:00:00.0000000Z"));
    answerWith({}, 1); // one file's tags were edited
    answerWith(song, 1);
    answerWith({}, 0);
    const Result<ParsedAccountLibrary> edited = resultOf(rig.client.fetchLibrary(rig.bearer, mark));
    QVERIFY(edited);
    QVERIFY(!edited.value().unchanged);
    QCOMPARE(edited.value().tracks.size(), 1);
}

void TstMusicServices::anUnexplainedSongIsReadForItsKind_data()
{
    QTest::addColumn<QList<QByteArray>>("parts");
    QTest::addColumn<int>("status");
    QTest::addColumn<lmp::platform::AudioCodec>("codec");
    QTest::addColumn<int>("bits");

    using lmp::platform::AudioCodec;
    const QByteArray start = mp4Part("ftyp", "M4A ");
    const QByteArray lossless = mp4Description("alac", 24);
    // The sound stands first and is far longer than what is read.
    const QByteArray soundFirst = start + QByteArray::fromHex("03000000") + "mdat" + QByteArray(100, '\0');

    QTest::newRow("lossless") << QList{start + lossless} << 206 << AudioCodec::Alac << 24;
    QTest::newRow("aac") << QList{start + mp4Description("mp4a", 16)} << 206 << AudioCodec::Aac << 0;
    QTest::newRow("described at the end") << QList{soundFirst, lossless} << 206 << AudioCodec::Alac << 24;
    QTest::newRow("whole file sent") << QList{start + lossless} << 200 << AudioCodec::Unknown << 0;
    QTest::newRow("words instead of a song") << QList<QByteArray>{"{\"subsonic-response\":{}}"} << 206 << AudioCodec::Unknown << 0;
    QTest::newRow("nothing") << QList<QByteArray>{""} << 206 << AudioCodec::Unknown << 0;
    QTest::newRow("cut off after the kind") << QList{start + lossless.first(60)} << 206 << AudioCodec::Alac << 0;
    QTest::newRow("cut off before it") << QList{start + lossless.first(20), lossless.first(20)} << 206 << AudioCodec::Unknown << 0;
}

// Some servers say neither depth nor kind, and an .m4a can hold either.
void TstMusicServices::anUnexplainedSongIsReadForItsKind()
{
    QFETCH(QList<QByteArray>, parts);
    QFETCH(int, status);
    QFETCH(lmp::platform::AudioCodec, codec);
    QFETCH(int, bits);

    Rig rig(AccountServerKind::Subsonic);
    rig.transport.script(rest("getSong"), subsonic({{QStringLiteral("song"),
                                                     QJsonObject{{QStringLiteral("suffix"), QStringLiteral("m4a")},
                                                                 {QStringLiteral("bitRate"), 1411}}}}));
    for (const QByteArray& part : std::as_const(parts)) {
        rig.transport.script(rest("download"), FakeHttpTransport::ok(part, status));
    }
    const QString link = songLink(serverOf(AccountServerKind::Subsonic), QStringLiteral("1"));
    const auto answer = resultOf(rig.client.resolve(rig.bearer, link));
    QVERIFY(answer);
    const remote::ResolvedStream stream = remote::parseResolvedStream(answer.value());
    QVERIFY(stream.streamUrl.contains(QStringLiteral("format=raw")));
    QCOMPARE(stream.format.has_value(), codec != lmp::platform::AudioCodec::Unknown);
    QCOMPARE(stream.format.value_or(lmp::platform::AudioFormat{}).codec, codec);
    QCOMPARE(stream.format.value_or(lmp::platform::AudioFormat{}).bitsPerSample, bits);
    QCOMPARE(rig.transport.requestCount(rest("download")), parts.size());
}

void TstMusicServices::subsonicPlaylistIsEmptiedFromTheEnd()
{
    Rig rig(AccountServerKind::Subsonic);
    rig.transport.script(rest("getPlaylist"),
                         subsonic({{QStringLiteral("playlist"),
                                    QJsonObject{{QStringLiteral("entry"), subsonicSongs(0, 130)}}}}));
    rig.transport.script(rest("updatePlaylist"), subsonic({}));
    rig.transport.script(rest("updatePlaylist"), subsonic({}));
    QVERIFY(resultOf(rig.client.updatePlaylist(rig.bearer, QStringLiteral("p"), R"({"tracks":[]})")));

    const auto places = [&rig](int request) {
        return QUrlQuery(rig.transport.requests.at(request).url).allQueryItemValues(QStringLiteral("songIndexToRemove"));
    };
    QCOMPARE(places(1).size(), 100);
    QCOMPARE(places(1).first(), QStringLiteral("30"));
    QCOMPARE(places(2).size(), 30);
    QCOMPARE(places(2).first(), QStringLiteral("0"));
}

void TstMusicServices::aNewPlaylistIsFoundWhenTheServerDoesNotNameIt()
{
    Rig rig(AccountServerKind::Subsonic);
    const auto playlist = [](const QString& id, const QString& name, const QString& created) {
        return QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), name}, {QStringLiteral("created"), created}};
    };
    const QJsonArray lists{playlist(QStringLiteral("7"), QStringLiteral("Rain"), QStringLiteral("2027-01-01T10:00:00.000Z")),
                           playlist(QStringLiteral("9"), QStringLiteral("Rain"), QStringLiteral("2027-01-02T10:00:00.000Z")),
                           playlist(QStringLiteral("8"), QStringLiteral("Rain"), QStringLiteral("2027-01-01T12:00:00.000Z")),
                           playlist(QStringLiteral("10"), QStringLiteral("Sun"), QStringLiteral("2027-01-03T10:00:00.000Z"))};
    rig.transport.script(rest("createPlaylist"), subsonic({}));
    rig.transport.script(rest("getPlaylists"),
                         subsonic({{QStringLiteral("playlists"), QJsonObject{{QStringLiteral("playlist"), lists}}}}));

    const auto created =
        resultOf(rig.client.createPlaylist(rig.bearer, json({{QStringLiteral("name"), QStringLiteral("Rain")}})));
    QVERIFY(created);
    QCOMPARE(created.value().id, QStringLiteral("9"));
}

void TstMusicServices::playsToldAlreadyAreNotToldAgain()
{
    Rig rig(AccountServerKind::Subsonic);
    const auto played = [](const QString& event, const QString& link) {
        return QJsonObject{{QStringLiteral("eventId"), event},
                           {QStringLiteral("track"), QJsonObject{{QStringLiteral("sourceUrl"), link}}}};
    };
    const AccountServer server = serverOf(AccountServerKind::Subsonic);
    const QJsonArray events{played(QStringLiteral("a"), songLink(server, QStringLiteral("1"))),
                            played(QStringLiteral("b"), QStringLiteral("https://example.com/other")),
                            played(QStringLiteral("c"), songLink(server, QStringLiteral("gone"))),
                            played(QStringLiteral("d"), songLink(server, QStringLiteral("2")))};
    rig.transport.script(rest("scrobble"), subsonic({}));
    rig.transport.script(rest("scrobble"), subsonicError(70));
    rig.transport.script(rest("scrobble"), FakeHttpTransport::failed(FailureKind::Network));
    const Result<QStringList> accepted = resultOf(
        rig.client.postHistoryBatch(rig.bearer, json({{QStringLiteral("events"), events}}),
                                    {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
    QVERIFY(accepted);
    QCOMPARE(accepted.value(), QStringList({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
}

void TstMusicServices::jellyfinSongsAreReadAndConvertedWhenNeeded()
{
    Rig rig(AccountServerKind::Jellyfin);
    const QJsonObject song{
        {QStringLiteral("Id"), QStringLiteral("5f")},
        {QStringLiteral("Name"), QStringLiteral("Tidewater")},
        {QStringLiteral("Artists"), QJsonArray{QStringLiteral("One"), QStringLiteral("Two")}},
        {QStringLiteral("AlbumId"), QStringLiteral("aa")},
        {QStringLiteral("AlbumPrimaryImageTag"), QStringLiteral("tag")},
        {QStringLiteral("RunTimeTicks"), 125'000'000},
        {QStringLiteral("UserData"), QJsonObject{{QStringLiteral("IsFavorite"), true}, {QStringLiteral("PlayCount"), 4}}}};
    rig.transport.script(QStringLiteral("/home/Items"),
                         FakeHttpTransport::ok(json({{QStringLiteral("Items"), QJsonArray{song}}})));
    rig.transport.script(QStringLiteral("/home/Items"), FakeHttpTransport::ok(R"({"Items":[]})"));
    const Result<ParsedAccountLibrary> library = resultOf(rig.client.fetchLibrary(rig.bearer));
    QVERIFY(library);
    QCOMPARE(library.value().tracks.size(), 1);
    const AccountLibraryTrack& read = library.value().tracks.first();
    QCOMPARE(read.track.artist, QStringLiteral("One, Two"));
    QCOMPARE(read.track.durationSec, 12.5);
    QCOMPARE(coverIdFrom(read.track.artworkUrl), QStringLiteral("aa"));
    QVERIFY(read.liked);
    QCOMPARE(read.playCount, 4);

    for (const auto& [container, way] : {std::pair{"mov,mp4,m4a", "static=true"}, std::pair{"wv", "stream.flac"}}) {
        const QJsonObject file{{QStringLiteral("Id"), QStringLiteral("5f")},
                               {QStringLiteral("Container"), QLatin1StringView(container)}};
        rig.transport.script(QStringLiteral("/home/Items"),
                             FakeHttpTransport::ok(json({{QStringLiteral("Items"), QJsonArray{file}}})));
        const auto answer = resultOf(rig.client.resolve(rig.bearer, read.track.sourceUrl));
        QVERIFY(answer);
        const QString stream = remote::parseResolvedStream(answer.value()).streamUrl;
        QVERIFY(stream.startsWith(rig.client.mediaTrust().directFiles));
        QVERIFY2(stream.contains(QLatin1StringView(way)), container);
    }
    for (const net::HttpRequest& request : std::as_const(rig.transport.requests)) {
        QVERIFY(request.url.toString().startsWith(Address));
        QVERIFY(!request.url.toString().contains(QStringLiteral("secret")));
        QVERIFY(net::findHeader(request.headers, "Authorization").contains("Token=\"secret\""));
    }
}

void TstMusicServices::jellyfinSignInNamesADevice()
{
    Rig rig(AccountServerKind::Jellyfin);
    rig.transport.script(QStringLiteral("/home/Users/AuthenticateByName"),
                         FakeHttpTransport::ok(R"({"AccessToken":"t","User":{"Id":"u"}})"));
    const Result<QString> session = resultOf(rig.client.signInWithPassword(QStringLiteral("ada"), QStringLiteral("pw")));
    QVERIFY(session);
    const QJsonObject kept = account::services::unpackSession(session.value());
    QCOMPARE(kept.keys(), QStringList({QStringLiteral("device"), QStringLiteral("token"), QStringLiteral("user")}));
    QVERIFY(net::findHeader(rig.transport.requests.first().headers, "Authorization")
                .contains(kept.value(QStringLiteral("device")).toString().toUtf8()));
}

void TstMusicServices::embyIsToldFromJellyfin()
{
    FakeHttpTransport transport;
    AccountClient client(transport, PrivateConfig{});
    const auto describedAs = [&](AccountServerKind kind, const char* info) {
        transport.script(QStringLiteral("/System/Info/Public"), FakeHttpTransport::ok(info));
        return resultOf(client.describeServer(
            {.origin = QStringLiteral("https://music.example.com"), .path = QStringLiteral("/web/index.html"), .kind = kind}));
    };
    const char* emby = R"({"ServerName":"Den","Version":"4.10.3.0","Id":"1"})";
    const char* jellyfin = R"({"ServerName":"Den","Version":"12.4","Id":"1","ProductName":"Jellyfin Server"})";
    const Result<AccountServer> found = describedAs(AccountServerKind::Emby, emby);
    QVERIFY(found);
    QCOMPARE(found.value().kind, AccountServerKind::Emby);
    QCOMPARE(found.value().path, QString());
    QCOMPARE(found.value().name, QStringLiteral("Den"));
    QVERIFY(!describedAs(AccountServerKind::Emby, jellyfin));
    QVERIFY(!describedAs(AccountServerKind::Jellyfin, emby));
}

void TstMusicServices::embyPlaysNameTheirSession()
{
    Rig rig(AccountServerKind::Emby);
    for (const char* path : {"/home/Sessions/Playing", "/home/Sessions/Playing/Stopped"}) {
        rig.transport.script(QLatin1StringView(path), FakeHttpTransport::ok(""));
    }
    const QJsonObject song{{QStringLiteral("sourceUrl"), songLink(serverOf(AccountServerKind::Emby), QStringLiteral("7"))}};
    const QJsonArray events{QJsonObject{{QStringLiteral("eventId"), QStringLiteral("one")},
                                        {QStringLiteral("positionSec"), 5},
                                        {QStringLiteral("track"), song}}};
    const QByteArray batch = json({{QStringLiteral("events"), events}});
    QVERIFY(resultOf(rig.client.postHistoryBatch(rig.bearer, batch, {QStringLiteral("one")})));
    QCOMPARE(rig.transport.requests.size(), 2);
    const auto sessionOf = [&rig](int request) {
        return QJsonDocument::fromJson(rig.transport.requests.at(request).body)[QStringLiteral("PlaySessionId")].toString();
    };
    QVERIFY(!sessionOf(0).isEmpty());
    QCOMPARE(sessionOf(1), sessionOf(0));
}

void TstMusicServices::embyPlaylistsAreNeverEmptyInBetween()
{
    Rig rig(AccountServerKind::Emby);
    const QString entries = QStringLiteral("/home/Playlists/5/Items");
    rig.transport.script(entries, FakeHttpTransport::ok(R"({"Items":[{"Id":"1","PlaylistItemId":"11"},{"Id":"2","PlaylistItemId":"12"}]})"));
    rig.transport.script(entries, FakeHttpTransport::ok("{}"));
    rig.transport.script(entries, FakeHttpTransport::ok(""));
    const auto song = [](const QString& id) {
        return QJsonObject{{QStringLiteral("sourceUrl"), songLink(serverOf(AccountServerKind::Emby), id)}};
    };
    const QJsonArray songs{song(QStringLiteral("2")), song(QStringLiteral("1"))};
    QVERIFY(resultOf(rig.client.updatePlaylist(rig.bearer, QStringLiteral("5"), json({{QStringLiteral("tracks"), songs}}))));
    QCOMPARE(rig.transport.requests.size(), 3);
    QCOMPARE(rig.transport.requests.at(1).method, net::HttpMethod::Post);
    QCOMPARE(queryValue(rig.transport.requests.at(1), QStringLiteral("ids")), QStringLiteral("2,1"));
    QCOMPARE(rig.transport.requests.at(2).method, net::HttpMethod::Delete);
    QCOMPARE(queryValue(rig.transport.requests.at(2), QStringLiteral("entryIds")), QStringLiteral("11,12"));
}

void TstMusicServices::embyLyricsAreSubtitles()
{
    FakeHttpTransport transport;
    account::services::EmbyService service(transport);
    const account::services::ServiceAccess access{.address = Address, .session = {{QStringLiteral("user"), QStringLiteral("u")}}};
    const QByteArray found = R"({"Items":[{"Id":"6","MediaSources":[{"Id":"m6","MediaStreams":[)"
                             R"({"Type":"Audio","Index":0},{"Type":"Subtitle","Index":1}]}]}]})";
    transport.script(QStringLiteral("/home/Items"), FakeHttpTransport::ok(found));
    transport.script(QStringLiteral("/home/Items/6/m6/Subtitles/1/Stream.js"),
                     FakeHttpTransport::ok(R"({"TrackEvents":[{"Text":"One","StartPositionTicks":55000000},{"Text":"Two"}]})"));
    const Result<account::services::ServiceLyrics> lyrics = resultOf(service.lyrics(access, QStringLiteral("6")));
    QVERIFY(lyrics);
    QCOMPARE(lyrics.value().plain, QStringLiteral("One\nTwo"));
    QCOMPARE(lyrics.value().synced.size(), 1);
    QCOMPARE(lyrics.value().synced.first().timeMs, 5500);

    transport.script(QStringLiteral("/home/Items"), FakeHttpTransport::ok(R"({"Items":[{"Id":"6"}]})"));
    QVERIFY(resultOf(service.lyrics(access, QStringLiteral("6"))).value().plain.isEmpty());
}

void TstMusicServices::otherRequestsAskNobody()
{
    Rig rig(AccountServerKind::Jellyfin);
    const auto answer = resultOf(rig.client.languageCatalog(rig.bearer));
    QVERIFY(!answer);
    QCOMPARE(answer.failure().kind, FailureKind::NotFound);
    const auto foreign = resultOf(rig.client.resolve(rig.bearer, QStringLiteral("https://example.com/watch?v=1")));
    QCOMPARE(foreign.failure().kind, FailureKind::NotFound);
    const auto preferences = resultOf(rig.client.preferencesDocument(rig.bearer));
    QVERIFY(preferences);
    QVERIFY(rig.transport.requests.isEmpty());
}

QTEST_GUILESS_MAIN(TstMusicServices)
#include "tst_music_services.moc"
