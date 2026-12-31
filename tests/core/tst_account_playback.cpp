#include <QFuture>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QFile>
#include <QTest>
#include <QUrl>

#include <optional>

#include "AccountSessionFixture.h"
#include "ModeServiceFixture.h"
#include "PlayerFixture.h"
#include "core/account/AccountUrlPolicy.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/playback/AccountSongPreparer.h"
#include "core/playback/AccountTrackSourceResolver.h"
#include "core/remote/RemoteMusicService.h"
#include "core/playback/PlaybackSourceRouter.h"
#include "core/playback/QueueTrackIdentity.h"
#include "core/model/CatalogSourceKey.h"
#include "core/remote/MediaAddresses.h"
#include "core/settings/SettingKeys.h"
#include "platform/INetworkStatus.h"

using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::PlayerController;
using lmp::core::Result;
using lmp::core::Track;
using lmp::test::AccountSessionFixture;
using lmp::test::FakeHttpTransport;
using Notice = lmp::core::PlayerController::PlaybackNotice;
namespace remote = lmp::core::remote;

namespace {

constexpr qint64 kNowMs = 1'700'000'000'000;
const QString kMedia = QStringLiteral("https://media.example.test");

QString streamToken(qint64 offsetMs)
{
    return QStringLiteral("stream.") + QString::number(kNowMs + offsetMs) + QStringLiteral(".signature");
}

QString freshStream(const QString& id = QStringLiteral("a"))
{
    return kMedia + QStringLiteral("/v1/stream/") + id + QStringLiteral("?media_token=") + streamToken(5 * 60 * 1000);
}

class FakeNetworkStatus final : public lmp::platform::INetworkStatus {
public:
    [[nodiscard]] bool online() const override { return true; }
    [[nodiscard]] bool metered() const override { return isMetered; }
    void setChangeHandler(ChangeHandler) override {}

    bool isMetered = false;
};

Track remoteSong(const QString& title = QStringLiteral("Remote"))
{
    Track track;
    track.title = title;
    track.sourceKind = QStringLiteral("remote");
    track.remoteId = title;
    track.sourceUrl = QStringLiteral("https://music.example.test/t/") + title;
    track.durationSeconds = 200.0;
    return track;
}

template <typename T>
[[nodiscard]] Result<T> resultOf(const QFuture<Result<T>>& future)
{
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); }, 3000)) {
        return Failure::of(FailureKind::Unknown, QStringLiteral("did not finish"));
    }
    return future.result();
}

QByteArray resolveAnswer(const QString& stream)
{
    return "{\"result\":{\"streamUrl\":\"" + stream.toUtf8() + "\",\"artworkUrl\":\"\"}}";
}

const QString kStationId = QStringLiteral("11111111-2222-4333-8444-555555555551");

// A station or an episode as the built-in service names it.
Track broadcast(const QString& id)
{
    return lmp::core::catalog::trackOfServiceId(id).value_or(Track{});
}

QByteArray addressAnswer(const QString& own, const QString& relay, bool isQuiet = false)
{
    return QJsonDocument(QJsonObject{{QStringLiteral("url"), own},
                                     {QStringLiteral("relayUrl"), relay},
                                     {QStringLiteral("isQuiet"), isQuiet}})
        .toJson(QJsonDocument::Compact);
}

// The resolver over the remote facade; signIn() validates a session and
// enters Account mode.
struct ResolverFixture {
    ResolverFixture()
        : session(modes.session)
        , catalog(modes.session.client)
        , remoteMusic({.mode = modes.modes,
                       .session = modes.session.service,
                       .account = modes.session.client,
                       .catalog = catalog})
        , resolver({.remote = remoteMusic,
                    .settings = modes.session.settings,
                    .network = network,
                    .mediaTrust = [] { return lmp::core::account::AccountMediaTrust{.origin = kMedia}; },
                    .now = [] { return kNowMs; }})
    {
        modes.modes.start();
    }

    [[nodiscard]] bool signIn()
    {
        return modes.validate(QStringLiteral("a")) && modes.modes.setMode(lmp::core::mode::SourceMode::Account);
    }

    [[nodiscard]] int resolveCalls() const { return session.transport.requestCount(QStringLiteral("/v1/music/resolve")); }

    lmp::test::ModeServiceFixture modes;
    AccountSessionFixture& session;
    FakeNetworkStatus network;
    lmp::core::catalog::CatalogClient catalog;
    lmp::core::remote::RemoteMusicService remoteMusic;
    lmp::core::AccountTrackSourceResolver resolver;
};

} // namespace

// Account mode playback: stream address rules, the account resolver, the
// router, and what the player does when a remote song fails.
class AccountPlaybackTest : public QObject {
    Q_OBJECT

private slots:
    void streamAddressRules();
    void artworkAddressRules();
    void resolveAnswerParsing();
    void freshSavedStreamIsPlayedAsIs();
    void songIsResolvedThroughTheService();
    void broadcastsPlayFromTheirOwnAddressFirst();
    void aQuietStationIsAskedForAgain();
    void aChosenServerResolvesItsBroadcasts();
    void dataSaverAsksForLowQualityOnMeteredConnections();
    void untrustedStreamsAreRefused();
    void resolveNeedsASessionAndAnAddress();
    void rejectedSessionSignsOut();
    void refreshAlwaysAsksTheService();
    void theNextSongsAreToldOfOnce();
    void aChosenServerIsNotToldOfTheNextSongs();
    void routerSendsSongsByModeAndKind();
    void routerSendsRadiometasStationsToIt();
    void aDownloadedFilePlaysFromDisk();
    void aDownloadedAccountSongStaysTheAccountSong();
    void resolveFailuresAreAnnounced();
    void aSongWaitsWhileASourceIsOffered();
    void remoteFailuresInARowStopWithANotice();
    void failedStreamIsFetchedAgainWhereItStopped();
    void aPlaceChosenDuringRecoveryIsKept();
    void streamRecoveryIsLimitedPerWindow();
    void failedRecoveryPausesOnTheSong();
    void eachSongGetsItsOwnStreamTries();
    void aStreamThatNeverStartsIsSkipped();
};

void AccountPlaybackTest::streamAddressRules()
{
    QCOMPARE(remote::accountStreamUrl(kMedia + QStringLiteral("/v1/stream/a?x=1#frag"), kMedia),
             kMedia + QStringLiteral("/v1/stream/a?x=1"));
    // Host and path compare without case; the scheme must be written in
    // lower case, as the http(s) check always required.
    QCOMPARE(remote::accountStreamUrl(QStringLiteral("https://MEDIA.example.test/V1/Stream/a"), kMedia),
             QStringLiteral("https://MEDIA.example.test/V1/Stream/a"));
    QVERIFY(remote::accountStreamUrl(QStringLiteral("HTTPS://media.example.test/v1/stream/a"), kMedia).isEmpty());
    QVERIFY(remote::accountStreamUrl(QStringLiteral("https://other.example.test/v1/stream/a"), kMedia).isEmpty());
    QVERIFY(remote::accountStreamUrl(kMedia + QStringLiteral("/v1/streams/a"), kMedia).isEmpty());
    QVERIFY(remote::accountStreamUrl(QStringLiteral("C:/Music/a.mp3"), kMedia).isEmpty());
    QVERIFY(remote::isUnderBaseAddress(kMedia + QStringLiteral("/v1/stream/x"), kMedia + QStringLiteral("//"),
                                       u"/v1/stream/"));
    QVERIFY(!remote::isUnderBaseAddress(QStringLiteral("/v1/stream/x"), QString(), u"/v1/stream/"));

    QCOMPARE(remote::trustedAccountStreamUrl(freshStream(), kMedia, kNowMs), freshStream());
    const QString expiring = kMedia + QStringLiteral("/v1/stream/a?media_token=") + streamToken(10 * 1000);
    QVERIFY(remote::trustedAccountStreamUrl(expiring, kMedia, kNowMs).isEmpty());
    QVERIFY(remote::trustedAccountStreamUrl(freshStream(), QString(), kNowMs).isEmpty());
}

void AccountPlaybackTest::artworkAddressRules()
{
    QCOMPARE(remote::accountArtworkUrl(QStringLiteral("https://images.example.test/a.jpg"), kMedia),
             QStringLiteral("https://images.example.test/a.jpg"));
    QCOMPARE(remote::accountArtworkUrl(QStringLiteral("data:image/png;base64,AA"), kMedia),
             QStringLiteral("data:image/png;base64,AA"));
    QCOMPARE(remote::accountArtworkUrl(kMedia + QStringLiteral("/v1/artwork?url=x#f"), kMedia),
             kMedia + QStringLiteral("/v1/artwork?url=x"));
    QVERIFY(remote::accountArtworkUrl(QStringLiteral("https://other.example.test/v1/artwork?url=x"), kMedia).isEmpty());
}

void AccountPlaybackTest::resolveAnswerParsing()
{
    const remote::ResolvedStream parsed =
        remote::parseResolvedStream("{\"result\":{\"streamUrl\":\"s\",\"artworkUrl\":\"a\"}}");
    QCOMPARE(parsed.streamUrl, QStringLiteral("s"));
    QCOMPARE(parsed.artworkUrl, QStringLiteral("a"));
    QVERIFY(remote::parseResolvedStream("{\"streamUrl\":\"s\"}").streamUrl.isEmpty());
    QVERIFY(remote::parseResolvedStream("{\"result\":{\"streamUrl\":5}}").streamUrl.isEmpty());
    QVERIFY(remote::parseResolvedStream("nope").streamUrl.isEmpty());

    QVERIFY(!parsed.format.has_value());
    const remote::ResolvedStream alac = remote::parseResolvedStream(
        "{\"result\":{\"streamUrl\":\"s\",\"audio\":{\"codec\":\"alac\",\"lossless\":true,\"bitDepth\":24,"
        "\"sampleRate\":48000,\"bitrate\":1765707}}}");
    QVERIFY(alac.format.has_value());
    QCOMPARE(alac.format->codec, lmp::platform::AudioCodec::Alac);
    QCOMPARE(alac.format->bitsPerSample, 24);
    QCOMPARE(alac.format->sampleRateHz, 48000);
    QCOMPARE(alac.format->bitrate, 1765707);
    // A codec the app doesn't know says nothing; an impossible value is left out.
    QVERIFY(!remote::parseResolvedStream("{\"result\":{\"audio\":{\"codec\":\"ape\",\"bitDepth\":24}}}").format);
    QVERIFY(!remote::parseResolvedStream("{\"result\":{\"audio\":\"flac\"}}").format);
    QCOMPARE(remote::parseResolvedStream("{\"result\":{\"audio\":{\"codec\":\"flac\",\"bitDepth\":-3}}}").format->bitsPerSample, 0);
}

void AccountPlaybackTest::freshSavedStreamIsPlayedAsIs()
{
    ResolverFixture fixture;
    Track track = remoteSong();
    track.filePath = freshStream();
    const Result<lmp::core::TrackSource> resolved = resultOf(fixture.resolver.resolve(track));
    QVERIFY(resolved.isOk());
    QCOMPARE(resolved.value().url, QUrl(freshStream()));
    QVERIFY(fixture.session.transport.requests.isEmpty());
}

void AccountPlaybackTest::songIsResolvedThroughTheService()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    fixture.session.transport.script(QStringLiteral("/v1/music/resolve"),
                                     FakeHttpTransport::ok(resolveAnswer(freshStream(QStringLiteral("b")))));
    const Result<lmp::core::TrackSource> resolved = resultOf(fixture.resolver.resolve(remoteSong()));
    QVERIFY(resolved.isOk());
    QCOMPARE(resolved.value().url, QUrl(freshStream(QStringLiteral("b"))));
    const QJsonObject body = QJsonDocument::fromJson(fixture.session.transport.requests.last().body).object();
    QCOMPARE(body.value(QLatin1StringView("url")).toString(), QStringLiteral("https://music.example.test/t/Remote"));
    QVERIFY(!body.contains(QLatin1StringView("quality")));
    QVERIFY(!body.contains(QLatin1StringView("background")));
    QCOMPARE(fixture.session.transport.requests.last().header("Authorization"), QByteArray("Bearer bearer-a"));
}

void AccountPlaybackTest::broadcastsPlayFromTheirOwnAddressFirst()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    const QString stationPath = QStringLiteral("/v1/music/stations/") + kStationId + QStringLiteral("/address");
    const QString own = QStringLiteral("https://radio.example.test/live");
    const QString relay = freshStream(QStringLiteral("stations/1"));
    const Track station = broadcast(QStringLiteral("station:") + kStationId);

    fixture.session.transport.script(stationPath, FakeHttpTransport::ok(addressAnswer(own, relay)));
    const Result<lmp::core::TrackSource> first = resultOf(fixture.resolver.resolve(station));
    QVERIFY(first.isOk());
    QCOMPARE(first.value().url, QUrl(own));
    QCOMPARE(first.value().reach, lmp::platform::BroadcastReach::InternetOnly);

    // Once that failed, through the service.
    fixture.session.transport.script(stationPath, FakeHttpTransport::ok(addressAnswer(own, relay)));
    const Result<lmp::core::TrackSource> second = resultOf(fixture.resolver.refresh(station));
    QVERIFY(second.isOk());
    QCOMPARE(second.value().url, QUrl(relay));

    fixture.session.transport.script(
        stationPath,
        FakeHttpTransport::ok(addressAnswer(own, QStringLiteral("https://other.example.test/v1/stream/stations/1"))));
    QCOMPARE(resultOf(fixture.resolver.refresh(station)).failure().kind, FailureKind::NotFound);

    fixture.session.transport.script(QStringLiteral("/v1/music/podcasts/episodes/7-1a/address"),
                                     FakeHttpTransport::ok(addressAnswer(own, relay)));
    QVERIFY(resultOf(fixture.resolver.resolve(broadcast(QStringLiteral("episode:7-1a")))).isOk());
    QCOMPARE(fixture.resolveCalls(), 0);
}

void AccountPlaybackTest::aQuietStationIsAskedForAgain()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    const QByteArray quiet = addressAnswer(QStringLiteral("https://radio.example.test/live"),
                                           freshStream(QStringLiteral("stations/1")), true);
    fixture.session.transport.script(QStringLiteral("/v1/music/stations/") + kStationId + QStringLiteral("/address"),
                                     FakeHttpTransport::ok(quiet));
    QVERIFY(!resultOf(fixture.resolver.refresh(broadcast(QStringLiteral("station:") + kStationId))).isOk());
}

void AccountPlaybackTest::aChosenServerResolvesItsBroadcasts()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    fixture.modes.modes.setAccountServerFeatures(QStringList{QStringLiteral("podcasts"), QStringLiteral("search")});
    fixture.session.transport.script(QStringLiteral("/v1/music/resolve"),
                                     FakeHttpTransport::ok(resolveAnswer(freshStream())));
    QVERIFY(resultOf(fixture.resolver.resolve(broadcast(QStringLiteral("episode:7-1a")))).isOk());
    QCOMPARE(fixture.resolveCalls(), 1);
}

void AccountPlaybackTest::dataSaverAsksForLowQualityOnMeteredConnections()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    fixture.session.settings.setBoolean(lmp::core::settings::keys::DataSaver, true);
    // Data saver alone, on an unmetered connection: normal quality.
    fixture.session.transport.script(QStringLiteral("/v1/music/resolve"), FakeHttpTransport::ok(resolveAnswer(freshStream())));
    QVERIFY(resultOf(fixture.resolver.resolve(remoteSong())).isOk());
    QVERIFY(!QJsonDocument::fromJson(fixture.session.transport.requests.last().body).object().contains(QLatin1StringView("quality")));

    fixture.network.isMetered = true;
    fixture.session.transport.script(QStringLiteral("/v1/music/resolve"), FakeHttpTransport::ok(resolveAnswer(freshStream())));
    QVERIFY(resultOf(fixture.resolver.resolve(remoteSong())).isOk());
    QCOMPARE(QJsonDocument::fromJson(fixture.session.transport.requests.last().body)
                 .object()
                 .value(QLatin1StringView("quality"))
                 .toString(),
             QStringLiteral("low"));
}

void AccountPlaybackTest::untrustedStreamsAreRefused()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    for (const QString& stream : {QStringLiteral("https://evil.example.test/v1/stream/a?media_token=") + streamToken(300000),
                                  kMedia + QStringLiteral("/v1/stream/a"), QString()}) {
        fixture.session.transport.script(QStringLiteral("/v1/music/resolve"), FakeHttpTransport::ok(resolveAnswer(stream)));
        QCOMPARE(resultOf(fixture.resolver.resolve(remoteSong())).failure().kind, FailureKind::NotFound);
    }
}

void AccountPlaybackTest::resolveNeedsASessionAndAnAddress()
{
    ResolverFixture fixture;
    QCOMPARE(resultOf(fixture.resolver.resolve(remoteSong())).failure().kind, FailureKind::NotAvailable);
    QVERIFY(fixture.signIn());
    Track noAddress = remoteSong();
    noAddress.sourceUrl.clear();
    QCOMPARE(resultOf(fixture.resolver.resolve(noAddress)).failure().kind, FailureKind::NotFound);
    QCOMPARE(fixture.resolveCalls(), 0);
}

void AccountPlaybackTest::rejectedSessionSignsOut()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    fixture.session.transport.script(QStringLiteral("/v1/music/resolve"),
                                     FakeHttpTransport::failed(FailureKind::Unauthorized, 401));
    QCOMPARE(resultOf(fixture.resolver.resolve(remoteSong())).failure().kind, FailureKind::Unauthorized);
    QTRY_COMPARE(fixture.session.service.state(), lmp::core::account::AccountSessionState::SignedOut);
}

void AccountPlaybackTest::refreshAlwaysAsksTheService()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    Track track = remoteSong();
    track.filePath = freshStream();
    fixture.session.transport.script(QStringLiteral("/v1/music/resolve"),
                                     FakeHttpTransport::ok(resolveAnswer(freshStream(QStringLiteral("c")))));
    const Result<lmp::core::TrackSource> refreshed = resultOf(fixture.resolver.refresh(track));
    QVERIFY(refreshed.isOk());
    QCOMPARE(refreshed.value().url, QUrl(freshStream(QStringLiteral("c"))));
    QCOMPARE(fixture.resolveCalls(), 1);
}

void AccountPlaybackTest::theNextSongsAreToldOfOnce()
{
    ResolverFixture service;
    QVERIFY(service.signIn());
    PlayerFixture fixture;
    const auto player = fixture.makeController();
    const lmp::core::AccountSongPreparer preparer(*player, service.resolver);
    QSignalSpy notices(player.get(), &PlayerController::playbackNotice);
    const QList<Track> songs{remoteSong(QStringLiteral("s0")), remoteSong(QStringLiteral("s1")),
                             remoteSong(QStringLiteral("s2")), remoteSong(QStringLiteral("s3"))};
    // The service refuses them all: nobody hears of it.
    for (int call = 0; call < 4; ++call) {
        service.session.transport.script(QStringLiteral("/v1/music/resolve"),
                                         FakeHttpTransport::failed(FailureKind::NotFound, 404));
    }

    player->playInContext(songs.first(), songs, lmp::core::Shuffle::Off);
    settle();
    QCOMPARE(service.resolveCalls(), 0);

    fixture.audio.start();
    QTRY_COMPARE(service.resolveCalls(), 2);
    const QJsonObject body = QJsonDocument::fromJson(service.session.transport.requests.last().body).object();
    QCOMPARE(body.value(QLatin1StringView("url")).toString(), songs.at(2).sourceUrl);
    QVERIFY(body.value(QLatin1StringView("background")).toBool());

    player->togglePlay();
    player->togglePlay();
    settle();
    QCOMPARE(service.resolveCalls(), 2);
    QCOMPARE(notices.count(), 0);

    player->next();
    settle();
    fixture.audio.start();
    QTRY_COMPARE(service.resolveCalls(), 4);
}

void AccountPlaybackTest::aChosenServerIsNotToldOfTheNextSongs()
{
    ResolverFixture fixture;
    QVERIFY(fixture.signIn());
    fixture.modes.modes.setAccountServerFeatures(QStringList{QStringLiteral("search")});
    fixture.resolver.prepare(remoteSong());
    settle();
    QCOMPARE(fixture.resolveCalls(), 0);
}

void AccountPlaybackTest::routerSendsRadiometasStationsToIt()
{
    lmp::test::ModeServiceFixture modes;
    modes.modes.start();
    QVERIFY(modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    FakeSourceResolver local;
    FakeSourceResolver account;
    FakeSourceResolver addons;
    FakeSourceResolver radiometa;
    lmp::core::PlaybackSourceRouter router(local, account, addons, radiometa, modes.modes);
    Track station = remoteSong();
    station.filePath.clear();
    station.sourceUrl =
        QStringLiteral("https://radiometa.addon.invalid/stations/960cf833-0601-11e8-ae97-52543be04c81");

    QVERIFY(router.canPlay(station));
    QVERIFY(resultOf(router.resolve(station)).isOk());
    QVERIFY(resultOf(router.refresh(station)).isOk());
    QCOMPARE(radiometa.calls, 1);
    QCOMPARE(radiometa.refreshCalls, 1);

    // Nobody else can play it, also not a playback addon.
    modes.modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    modes.modes.setRadiometaEnabled(false);
    QVERIFY(!router.canPlay(station));
    QCOMPARE(resultOf(router.resolve(station)).failure().kind, lmp::core::FailureKind::NotAvailable);
    QCOMPARE(addons.calls, 0);

    // An account's server is not asked either.
    QVERIFY(modes.validate(QStringLiteral("owner-a")));
    modes.modes.setAccountServerFeatures(QStringList{QStringLiteral("catalog")});
    QVERIFY(modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    QVERIFY(!router.canPlay(station));
    modes.modes.setRadiometaEnabled(true);
    QVERIFY(resultOf(router.resolve(station)).isOk());
    QCOMPARE(radiometa.calls, 2);
    QCOMPARE(account.calls, 0);
}

void AccountPlaybackTest::routerSendsSongsByModeAndKind()
{
    lmp::test::ModeServiceFixture modes;
    modes.modes.start();
    FakeSourceResolver local;
    FakeSourceResolver account;
    FakeSourceResolver addons;
    FakeSourceResolver radiometa;
    lmp::core::PlaybackSourceRouter router(local, account, addons, radiometa, modes.modes);
    QVERIFY(lmp::core::PlaybackSourceRouter::isRemote(remoteSong()));
    Track httpPath;
    httpPath.filePath = QStringLiteral("https://media.example.test/x");
    QVERIFY(lmp::core::PlaybackSourceRouter::isRemote(httpPath));

    Track file;
    file.filePath = QStringLiteral("C:/Music/a.mp3");
    QVERIFY(resultOf(router.resolve(file)).isOk());
    QCOMPARE(local.calls, 1);
    QCOMPARE(resultOf(router.resolve(remoteSong())).failure().kind, FailureKind::NotAvailable);
    QCOMPARE(resultOf(router.refresh(remoteSong())).failure().kind, FailureKind::NotAvailable);
    QCOMPARE(account.calls, 0);

    QVERIFY(modes.validate(QStringLiteral("owner-a")));
    QVERIFY(modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    QVERIFY(resultOf(router.resolve(remoteSong())).isOk());
    QCOMPARE(account.calls, 1);
    (void)resultOf(router.refresh(remoteSong()));
    QCOMPARE(account.refreshCalls, 1);
    QVERIFY(resultOf(router.resolve(file)).isOk());
    QCOMPARE(local.calls, 2);

    // Addons mode finds music; only a playback addon plays it.
    QVERIFY(modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    QVERIFY(!router.canPlay(remoteSong()));
    QCOMPARE(resultOf(router.resolve(remoteSong())).failure().kind, FailureKind::NotAvailable);
    modes.modes.setAddonAbilities(lmp::core::addon::AddonAbility::Stream);
    QVERIFY(!router.canPlay(remoteSong()));
    modes.modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    QVERIFY(router.canPlay(remoteSong()));
    QVERIFY(resultOf(router.resolve(remoteSong())).isOk());
    QCOMPARE(addons.calls, 1);
}

void AccountPlaybackTest::resolveFailuresAreAnnounced()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy notices(player.get(), &PlayerController::playbackNotice);

    fixture.resolver.broken.insert(remoteSong().sourceUrl);
    fixture.resolver.brokenKind = FailureKind::NotAvailable;
    player->playTrack(remoteSong());
    settle();
    QCOMPARE(notices.count(), 1);
    QCOMPARE(notices.last().at(0).value<Notice>(), Notice::NeedsMusicSource);

    fixture.resolver.brokenKind = FailureKind::NotFound;
    player->playTrack(remoteSong());
    settle();
    QCOMPARE(notices.count(), 2);
    QCOMPARE(notices.last().at(0).value<Notice>(), Notice::NoPlayableSource);
    QCOMPARE(notices.last().at(1).value<Track>().title, QStringLiteral("Remote"));

    // A song on this PC says that its file is gone.
    fixture.resolver.broken.insert(fixture.song(QStringLiteral("a")).filePath);
    player->playTrack(fixture.song(QStringLiteral("a")));
    settle();
    QCOMPARE(notices.count(), 3);
    QCOMPARE(notices.last().at(0).value<Notice>(), Notice::FileMissing);
}

void AccountPlaybackTest::aSongWaitsWhileASourceIsOffered()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    bool offered = true;
    player->setPlaybackSourceOffered([&offered]() { return offered; });
    QSignalSpy notices(player.get(), &PlayerController::playbackNotice);
    const Track online = remoteSong(QStringLiteral("r1"));
    fixture.resolver.broken.insert(online.sourceUrl);
    fixture.resolver.brokenKind = FailureKind::NotAvailable;

    player->playInContext(online, {online, fixture.song(QStringLiteral("a"))});
    settle();
    fixture.clock.advance(1000);
    settle();
    QCOMPARE(notices.count(), 1);
    QCOMPARE(notices.last().at(0).value<Notice>(), Notice::NeedsMusicSource);
    QCOMPARE(notices.last().at(2).value<FailureKind>(), FailureKind::NotAvailable);
    QCOMPARE(player->state(), PlayerController::State::Paused);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("r1"));

    // Once the source is there, Play goes on with the song.
    offered = false;
    fixture.resolver.broken.clear();
    player->togglePlay();
    settle();
    QVERIFY(!fixture.audio.opens.isEmpty());
}

void AccountPlaybackTest::remoteFailuresInARowStopWithANotice()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy notices(player.get(), &PlayerController::playbackNotice);
    QList<Track> songs;
    for (const char* name : {"r1", "r2", "r3", "r4"}) {
        songs.append(remoteSong(QString::fromLatin1(name)));
        fixture.resolver.broken.insert(songs.last().sourceUrl);
    }
    player->playInContext(songs.first(), songs);
    settle();
    fixture.clock.advance(250);
    settle();
    fixture.clock.advance(250);
    settle();
    QVERIFY(player->stoppedAfterBrokenTracks());
    QCOMPARE(player->currentTrack()->title, QStringLiteral("r3"));
    QCOMPARE(notices.count(), 4); // three songs, then the stop
    QCOMPARE(notices.last().at(0).value<Notice>(), Notice::RemoteFailuresStopped);
}

void AccountPlaybackTest::failedStreamIsFetchedAgainWhereItStopped()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->playInContext(remoteSong(QStringLiteral("r1")), {remoteSong(QStringLiteral("r1")), remoteSong(QStringLiteral("r2"))});
    settle();
    fixture.audio.start();
    fixture.audio.position(50.0);
    QCOMPARE(fixture.audio.opens.size(), 1);

    fixture.audio.fail();
    settle();
    QCOMPARE(fixture.resolver.refreshCalls, 1);
    QCOMPARE(fixture.audio.opens.size(), 2);
    QCOMPARE(fixture.audio.opens.last().startAtSeconds, 50.0);
    QVERIFY(fixture.audio.opens.last().autoplay);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("r1"));
    fixture.audio.start();
    QCOMPARE(player->state(), PlayerController::State::Playing);

    // Near the end it reopens a second before the end; at the start, from 0.
    fixture.audio.position(199.8);
    fixture.audio.fail();
    settle();
    QCOMPARE(fixture.audio.opens.last().startAtSeconds, 199.0);
    fixture.audio.start();
    fixture.audio.position(0.3);
    fixture.audio.fail();
    settle();
    QCOMPARE(fixture.audio.opens.last().startAtSeconds, 0.0);
}

void AccountPlaybackTest::aPlaceChosenDuringRecoveryIsKept()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->playTrack(remoteSong());
    settle();
    fixture.audio.start();
    fixture.audio.position(50.0);

    fixture.resolver.deferred = true;
    fixture.audio.fail();
    player->seek(120.0); // before the fresh address arrives
    fixture.resolver.finish(0);
    QCOMPARE(fixture.audio.opens.last().startAtSeconds, 120.0);
    QCOMPARE(player->positionSeconds(), 120.0);
}

void AccountPlaybackTest::streamRecoveryIsLimitedPerWindow()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->playTrack(remoteSong());
    settle();
    for (int attempt = 0; attempt < 3; ++attempt) {
        fixture.audio.start();
        fixture.audio.fail();
        settle();
        fixture.clock.advance(1000);
    }
    QCOMPARE(fixture.resolver.refreshCalls, 3);
    fixture.audio.start();
    fixture.audio.fail();
    settle();
    QCOMPARE(fixture.resolver.refreshCalls, 3); // the fourth in 20 s pauses
    QCOMPARE(player->state(), PlayerController::State::Paused);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("Remote"));

    // Play loads the song again; after a quiet spell the count starts over.
    const qsizetype opensBefore = fixture.audio.opens.size();
    player->togglePlay();
    settle();
    QCOMPARE(fixture.audio.opens.size(), opensBefore + 1);
    fixture.clock.advance(21000);
    fixture.audio.start();
    fixture.audio.fail();
    settle();
    QCOMPARE(fixture.resolver.refreshCalls, 4);
}

void AccountPlaybackTest::failedRecoveryPausesOnTheSong()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy notices(player.get(), &PlayerController::playbackNotice);
    player->playInContext(remoteSong(QStringLiteral("r1")), {remoteSong(QStringLiteral("r1")), remoteSong(QStringLiteral("r2"))});
    settle();
    fixture.audio.start();
    fixture.audio.position(30.0);
    fixture.resolver.refreshFailure = FailureKind::NotFound;
    fixture.audio.fail();
    settle();
    QCOMPARE(notices.count(), 1);
    QCOMPARE(notices.last().at(0).value<Notice>(), Notice::NoPlayableSource);
    QCOMPARE(player->state(), PlayerController::State::Paused);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("r1"));
    fixture.clock.advance(5000);
    settle();
    QCOMPARE(player->currentTrack()->title, QStringLiteral("r1")); // not skipped
    QCOMPARE(player->positionSeconds(), 30.0);
}

void AccountPlaybackTest::aDownloadedFilePlaysFromDisk()
{
    // A song shaped as the Offline page plays it: this PC's file, with the
    // address it was downloaded from.
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("Song-12345678.m4a"));
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("audio");
    }
    Track downloaded;
    downloaded.title = QStringLiteral("Song");
    downloaded.sourceKind = QStringLiteral("local");
    downloaded.filePath = path;
    downloaded.sourceUrl = QStringLiteral("https://music.example.test/song");

    lmp::test::ModeServiceFixture modes;
    modes.modes.start();
    FakeSourceResolver local;
    FakeSourceResolver account;
    FakeSourceResolver addons;
    FakeSourceResolver radiometa;
    lmp::core::PlaybackSourceRouter router(local, account, addons, radiometa, modes.modes);
    // With no music source at all, the file still plays.
    QVERIFY(resultOf(router.resolve(downloaded)).isOk());
    QCOMPARE(local.calls, 1);
    // In Account mode it is not streamed either.
    QVERIFY(modes.validate(QStringLiteral("owner-a")));
    QVERIFY(modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    QVERIFY(resultOf(router.resolve(downloaded)).isOk());
    QCOMPARE(local.calls, 2);
    QCOMPARE(account.calls, 0);
    // A stopped stream of it is found again on disk, not on the network.
    (void)resultOf(router.refresh(downloaded));
    QCOMPARE(account.refreshCalls, 0);
    // Its file gone, it is the network's again.
    QVERIFY(QFile::remove(path));
    (void)resultOf(router.resolve(downloaded));
    QCOMPARE(account.calls, 1);
}

void AccountPlaybackTest::eachSongGetsItsOwnStreamTries()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->playInContext(remoteSong(QStringLiteral("r1")), {remoteSong(QStringLiteral("r1")), remoteSong(QStringLiteral("r2"))});
    settle();
    // r1 fails three times and once more: it pauses on r1.
    for (int attempt = 0; attempt < 4; ++attempt) {
        fixture.audio.start();
        fixture.audio.fail();
        settle();
    }
    QCOMPARE(player->state(), PlayerController::State::Paused);
    QCOMPARE(fixture.resolver.refreshCalls, 3);
    // Next at once: r2's first failure is fetched again, not paused on.
    player->next();
    settle();
    QCOMPARE(player->currentTrack()->title, QStringLiteral("r2"));
    fixture.audio.start();
    fixture.audio.fail();
    settle();
    QCOMPARE(fixture.resolver.refreshCalls, 4);
    QVERIFY(player->state() != PlayerController::State::Paused);
}

void AccountPlaybackTest::aStreamThatNeverStartsIsSkipped()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->playInContext(remoteSong(QStringLiteral("r1")), {remoteSong(QStringLiteral("r1")), remoteSong(QStringLiteral("r2"))});
    settle();
    // Its address was found, but the audio player turns it down before it plays.
    fixture.audio.fail();
    settle();
    fixture.clock.advance(250);
    settle();
    QCOMPARE(fixture.resolver.refreshCalls, 0);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("r2"));
}

void AccountPlaybackTest::aDownloadedAccountSongStaysTheAccountSong()
{
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("Song-12345678.m4a"));
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("audio");
    }
    // The song as a playlist of the account has it...
    Track fromPlaylist = remoteSong(QStringLiteral("r9"));
    fromPlaylist.origin = QStringLiteral("account");
    // ...and as the Offline page hands it out: the library's account song,
    // with the downloaded file beside it.
    Track fromOffline = fromPlaylist;
    fromOffline.filePath = path;
    QCOMPARE(lmp::core::catalogSourceKey(fromOffline), lmp::core::catalogSourceKey(fromPlaylist));
    QCOMPARE(lmp::core::queueTrackIdentity(fromOffline), lmp::core::queueTrackIdentity(fromPlaylist));

    // In Account mode it plays from the file, not the network.
    lmp::test::ModeServiceFixture modes;
    modes.modes.start();
    QVERIFY(modes.validate(QStringLiteral("owner-a")));
    QVERIFY(modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    FakeSourceResolver local;
    FakeSourceResolver account;
    FakeSourceResolver addons;
    FakeSourceResolver radiometa;
    lmp::core::PlaybackSourceRouter router(local, account, addons, radiometa, modes.modes);
    QVERIFY(resultOf(router.resolve(fromOffline)).isOk());
    QCOMPARE(local.calls, 1);
    QCOMPARE(account.calls, 0);
}

QTEST_GUILESS_MAIN(AccountPlaybackTest)
#include "tst_account_playback.moc"
