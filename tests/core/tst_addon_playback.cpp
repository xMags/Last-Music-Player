#include <QTest>

#include <memory>

#include "ModeServiceFixture.h"
#include "PlayerFixture.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/addon/AddonTrackSourceResolver.h"
#include "core/db/TrackRepository.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::Shuffle;
using lmp::core::Track;
using lmp::core::TrackSource;
using lmp::core::addon::AddonSongPreparer;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddOutcome;
using lmp::core::addon::PlaysAnySong;
using lmp::core::mode::SourceMode;
using lmp::test::FakeHttpTransport;
using lmp::test::ModeServiceFixture;

namespace {

const QString kManifest = QStringLiteral("/manifest");
const QString kMatch = QStringLiteral("/v1/match");
const QString kFirst = QStringLiteral("http://127.0.0.1:4680");
const QString kSecond = QStringLiteral("https://second.example.test");
constexpr lmp::core::addon::AddonAbilities kPlays = PlaysAnySong | AddonAbility::Prepare;

Track song()
{
    Track track;
    track.title = QStringLiteral("Blue Sky");
    track.artist = QStringLiteral("Example Artist");
    track.sourceKind = QStringLiteral("remote");
    track.origin = QStringLiteral("melometa");
    track.sourceUrl = QStringLiteral("https://example.test/recording/1");
    return track;
}

FakeHttpTransport::Outcome offers(const QByteArray& id)
{
    return FakeHttpTransport::ok(R"({"candidates":[{"id":")" + id + R"(","title":"Blue Sky","artist":"Example Artist"}]})");
}

} // namespace

// The list of playback addons, and playing songs through them.
class AddonPlaybackTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void keepsAnAddonWithItsKeyOutsideTheSettings();
    void remembersAbilitiesAndTheLogo();
    void refusesWhatIsNotAWorkingAddon();
    void addingAnAddressAgainReplacesItsKey();
    void playsTheMatchingSongAndRemembersIt();
    void asksTheNextAddonWhenOneFails();
    void refreshSearchesAgain();
    void withoutAnAddonNothingPlays();
    void anAddonThatStopsWorkingSaysWhy();
    void preparesASongOnce();
    void eachSongPreparesTheNextOnesAgain();
    void aSongOutlivesItsAddon();
    void anEpisodePlaysOnlyFromItsOwnAddon();
    void copiesComeFromAnAddonThatAllowsThem();
    void aRadioAddonPlaysOnlyItsStations();
    void anAddonThatPreparesNothingIsOnlySearched();

private:
    [[nodiscard]] AddOutcome add(const QString& address, const QString& key = QStringLiteral("key a"),
                                 const QByteArray& abilities = {});
    [[nodiscard]] Result<TrackSource> resolve() { return finished(m_resolver->resolve(song())); }
    [[nodiscard]] static Result<TrackSource> finished(QFuture<Result<TrackSource>> future)
    {
        return ModeServiceFixture::outcomeOf(std::move(future))
            .value_or(lmp::core::Failure::of(FailureKind::Unknown, QStringLiteral("never finished")));
    }
    [[nodiscard]] FakeHttpTransport& transport() { return m_modes->session.transport; }

    std::unique_ptr<ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::db::TrackRepository> m_tracks;
    std::unique_ptr<lmp::core::addon::AddonTrackSourceResolver> m_resolver;
};

void AddonPlaybackTest::init()
{
    m_resolver.reset();
    m_tracks.reset();
    m_modes = std::make_unique<ModeServiceFixture>(true);
    m_modes->modes.start();
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_tracks = std::make_unique<lmp::core::db::TrackRepository>(m_modes->library.database());
    m_resolver = std::make_unique<lmp::core::addon::AddonTrackSourceResolver>(
        lmp::core::addon::AddonTrackSourceResolver::Dependencies{
            m_modes->addons, m_modes->addonClient, m_modes->modes, *m_tracks});
}

AddOutcome AddonPlaybackTest::add(const QString& address, const QString& key, const QByteArray& abilities)
{
    transport().script(kManifest, FakeHttpTransport::ok(
        R"({"name":"Example addon","contract":1,"capabilities":["match","stream","prepare")" + abilities + "]}"));
    // A search without a title is refused, with a key that is accepted.
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::InvalidResponse, 400));
    return ModeServiceFixture::outcomeOf(m_modes->addons.add(address, key)).value_or(AddOutcome::Busy);
}

void AddonPlaybackTest::keepsAnAddonWithItsKeyOutsideTheSettings()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QCOMPARE(m_modes->addons.abilities(), kPlays);
    QVERIFY(transport().requests.first().header("Authorization").isEmpty());
    const QString stored = m_modes->session.settings.string(lmp::core::settings::keys::PlaybackAddons);
    QVERIFY(stored.contains(kFirst));
    QVERIFY(!stored.contains(QStringLiteral("key a")));

    // Another start reads the same list.
    const lmp::core::addon::AddonList again({m_modes->session.settings, m_modes->session.secrets,
                                             m_modes->addonClient, m_modes->session.gate});
    QCOMPARE(again.addons(), m_modes->addons.addons());
    QCOMPARE(again.connections().first().key, QStringLiteral("key a"));

    m_modes->addons.setEnabled(again.addons().first().id, false);
    QVERIFY(!m_modes->addons.abilities());
    QVERIFY(m_modes->addons.connections().isEmpty());

    QVERIFY(m_modes->addons.removeAll());
    QVERIFY(m_modes->addons.addons().isEmpty());
    QVERIFY(m_modes->session.credentials.values.isEmpty());
}

void AddonPlaybackTest::remembersAbilitiesAndTheLogo()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QCOMPARE(m_modes->addons.addons().first().abilities, kPlays);
    transport().script(kManifest, FakeHttpTransport::ok(
        R"({"name":"Example addon","contract":1,"capabilities":["match","stream","home","search","later"],"logo":"/logo.svg"})"));
    QCOMPARE(add(kFirst), AddOutcome::Added);
    const lmp::core::addon::AddonAbilities both =
        PlaysAnySong | lmp::core::addon::AddonAbility::HomeRows | lmp::core::addon::AddonAbility::Search;
    QCOMPARE(m_modes->addons.addons().first().abilities, both);
    QCOMPARE(m_modes->addons.abilities(), both);

    const lmp::core::addon::AddonList again({m_modes->session.settings, m_modes->session.secrets,
                                             m_modes->addonClient, m_modes->session.gate});
    QCOMPARE(again.addons().first().abilities, both);
    QCOMPARE(again.addons().first().logoUrl, kFirst + QStringLiteral("/logo.svg"));
}

void AddonPlaybackTest::refusesWhatIsNotAWorkingAddon()
{
    const auto outcome = [this](const QString& address, const QString& key) {
        return ModeServiceFixture::outcomeOf(m_modes->addons.add(address, key)).value_or(AddOutcome::Busy);
    };
    const QString key = QStringLiteral("key");
    QCOMPARE(outcome(QStringLiteral("http://far.example.test"), key), AddOutcome::InvalidAddress);
    QCOMPARE(outcome(kFirst, QStringLiteral(" ")), AddOutcome::MissingKey);
    QVERIFY(transport().requests.isEmpty());

    transport().script(kManifest, FakeHttpTransport::failed(FailureKind::Network));
    QCOMPARE(outcome(kFirst, key), AddOutcome::Unreachable);
    transport().script(kManifest, FakeHttpTransport::ok("<html></html>"));
    QCOMPARE(outcome(kFirst, key), AddOutcome::NotAnAddon);
    transport().script(kManifest, FakeHttpTransport::ok(R"({"contract":2,"capabilities":["match","stream"]})"));
    QCOMPARE(outcome(kFirst, key), AddOutcome::Unsupported);
    transport().script(kManifest, FakeHttpTransport::ok(R"({"contract":1,"capabilities":["match","stream"]})"));
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Unauthorized, 401));
    QCOMPARE(outcome(kFirst, key), AddOutcome::WrongKey);
    transport().script(kManifest, FakeHttpTransport::ok(R"({"contract":1,"capabilities":["match","stream"]})"));
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Forbidden, 403));
    QCOMPARE(outcome(kFirst, key), AddOutcome::WrongKey);
    // The server is there, but what runs behind it is not.
    transport().script(kManifest, FakeHttpTransport::failed(FailureKind::Server, 503));
    QCOMPARE(outcome(kFirst, key), AddOutcome::Unreachable);
    transport().script(kManifest, FakeHttpTransport::failed(FailureKind::NotFound, 404));
    QCOMPARE(outcome(kFirst, key), AddOutcome::NotAnAddon);
    QVERIFY(m_modes->addons.addons().isEmpty());
    QVERIFY(m_modes->session.credentials.values.isEmpty());
}

void AddonPlaybackTest::addingAnAddressAgainReplacesItsKey()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QCOMPARE(add(kSecond), AddOutcome::Added);
    QCOMPARE(add(kFirst + QLatin1Char('/'), QStringLiteral("new key")), AddOutcome::Added);
    QCOMPARE(m_modes->addons.connections().size(), 2);
    QCOMPARE(m_modes->addons.connections().first().key, QStringLiteral("new key"));

    m_modes->addons.moveUp(m_modes->addons.addons().last().id);
    QCOMPARE(m_modes->addons.connections().first().baseUrl, kSecond);
}

void AddonPlaybackTest::playsTheMatchingSongAndRemembersIt()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    transport().requests.clear();
    transport().script(kMatch, offers("a/1"));
    transport().script(QStringLiteral("/v1/stream/a/1"), FakeHttpTransport::ok({}));
    const Result<TrackSource> source = resolve();
    QVERIFY(source.isOk());
    QCOMPARE(source.value().url.toString(QUrl::FullyEncoded),
             QStringLiteral("http://127.0.0.1:4680/v1/stream/a%2F1?access_token=key%20a"));
    QVERIFY(transport().requests.last().headersOnly);

    // The second time nothing is searched for.
    transport().script(QStringLiteral("/v1/stream/a/1"), FakeHttpTransport::ok({}));
    QVERIFY(resolve().isOk());
    QCOMPARE(transport().requestCount(kMatch), 1);
}

void AddonPlaybackTest::asksTheNextAddonWhenOneFails()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QCOMPARE(add(kSecond), AddOutcome::Added);
    transport().script(kMatch, offers("broken"));
    transport().script(QStringLiteral("/v1/stream/broken"), FakeHttpTransport::failed(FailureKind::Server, 502));
    transport().script(kMatch, offers("works"));
    transport().script(QStringLiteral("/v1/stream/works"), FakeHttpTransport::ok({}));
    const Result<TrackSource> source = resolve();
    QVERIFY(source.isOk());
    QCOMPARE(source.value().url.host(), QUrl(kSecond).host());

    // Neither has another song.
    Track other = song();
    other.title = QStringLiteral("Red Sky");
    other.sourceUrl += QStringLiteral("2");
    transport().script(kMatch, offers("a"));
    transport().script(kMatch, offers("b"));
    QCOMPARE(finished(m_resolver->resolve(other)).failure().kind, FailureKind::NotFound);
}

void AddonPlaybackTest::refreshSearchesAgain()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    for (const QByteArray& id : {QByteArrayLiteral("a"), QByteArrayLiteral("b")}) {
        transport().script(kMatch, offers(id));
        transport().script(QStringLiteral("/v1/stream/") + QString::fromLatin1(id), FakeHttpTransport::ok({}));
    }
    QVERIFY(resolve().isOk());
    const Result<TrackSource> source = finished(m_resolver->refresh(song()));
    QVERIFY(source.isOk());
    QCOMPARE(source.value().url.path(), QStringLiteral("/v1/stream/b"));
}

void AddonPlaybackTest::withoutAnAddonNothingPlays()
{
    QCOMPARE(resolve().failure().kind, FailureKind::NotAvailable);

    // An answer for a source that is no longer in use is dropped.
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QFuture<Result<TrackSource>> pending = m_resolver->resolve(song());
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    QVERIFY(transport().answer(kMatch, offers("a")));
    QCOMPARE(finished(pending).failure().kind, FailureKind::Cancelled);
}

void AddonPlaybackTest::anAddonThatStopsWorkingSaysWhy()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Network));
    QCOMPARE(resolve().failure().kind, FailureKind::Network);
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Unauthorized, 401));
    QCOMPARE(resolve().failure().kind, FailureKind::Unauthorized);

    // Its key was deleted outside the app.
    m_modes->session.credentials.values.clear();
    QCOMPARE(resolve().failure().kind, FailureKind::NotAvailable);
    QCOMPARE(m_modes->addons.abilities(), kPlays);
}

void AddonPlaybackTest::preparesASongOnce()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    const QString path = QStringLiteral("/v1/prepare/a");
    transport().script(kMatch, offers("a"));
    transport().script(path, FakeHttpTransport::ok({}, 202));
    m_resolver->prepare(song());
    QTRY_COMPARE(transport().requestCount(path), 1);
    m_resolver->prepare(song());
    QCoreApplication::processEvents();
    QCOMPARE(transport().requestCount(path), 1);

    // Its addon may have lost it by the time it comes up again.
    m_resolver->forgetPrepared();
    m_resolver->prepare(song());
    QTRY_COMPARE(transport().requestCount(path), 2);

    // Playing it then needs no search.
    const int searches = transport().requestCount(kMatch);
    transport().script(QStringLiteral("/v1/stream/a"), FakeHttpTransport::ok({}));
    QVERIFY(resolve().isOk());
    QCOMPARE(transport().requestCount(kMatch), searches);
}

void AddonPlaybackTest::eachSongPreparesTheNextOnesAgain()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    m_modes->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    PlayerFixture fixture;
    const auto player = fixture.makeController();
    const AddonSongPreparer preparer(*player, m_modes->modes, *m_resolver);

    QList<Track> songs;
    for (const char* const id : {"s0", "s1", "s2", "s3"}) {
        Track track = song();
        track.title = QString::fromLatin1(id);
        track.sourceUrl = lmp::core::addon::addonSongSourceUrl({m_modes->addons.addons().first().id, track.title});
        transport().script(QStringLiteral("/v1/prepare/") + track.title, FakeHttpTransport::ok({}, 202));
        songs.append(track);
    }
    const auto timesPrepared = [this](const char* id) {
        return transport().requestCount(QStringLiteral("/v1/prepare/") + QString::fromLatin1(id));
    };

    player->playInContext(songs.first(), songs, Shuffle::Off);
    settle();
    fixture.audio.start();
    QTRY_COMPARE(timesPrepared("s2"), 1);
    QCOMPARE(timesPrepared("s1"), 1);
    QCOMPARE(timesPrepared("s3"), 0);

    player->next();
    settle();
    fixture.audio.start();
    QTRY_COMPARE(timesPrepared("s2"), 2);
    QTRY_VERIFY(timesPrepared("s3") > 0);
    QCOMPARE(timesPrepared("s0"), 0);
}

void AddonPlaybackTest::aSongOutlivesItsAddon()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    Track liked = song();
    liked.origin = lmp::core::addon::AddonOrigin;
    liked.sourceUrl = lmp::core::addon::addonSongSourceUrl(
        {m_modes->addons.addons().first().id, QStringLiteral("own")});
    const QString own = QStringLiteral("/v1/stream/own");
    transport().script(own, FakeHttpTransport::ok({}));
    QVERIFY(finished(m_resolver->resolve(liked)).isOk());

    QVERIFY(m_modes->addons.removeAll());
    QCOMPARE(add(kSecond), AddOutcome::Added);
    transport().script(kMatch, offers("other"));
    transport().script(QStringLiteral("/v1/stream/other"), FakeHttpTransport::ok({}));
    const Result<TrackSource> source = finished(m_resolver->resolve(liked));
    QVERIFY(source.isOk());
    QCOMPARE(source.value().url.host(), QUrl(kSecond).host());
    QCOMPARE(transport().requestCount(own), 1);
}

void AddonPlaybackTest::anEpisodePlaysOnlyFromItsOwnAddon()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    transport().requests.clear();
    Track episode = song();
    episode.sourceUrl = lmp::core::addon::addonSongSourceUrl(
        {QStringLiteral("removed"), QStringLiteral("e1"), lmp::core::addon::AddonSongKind::Episode});
    // Another addon could only find a song of the same name.
    QCOMPARE(finished(m_resolver->resolve(episode)).failure().kind, FailureKind::NotFound);
    QVERIFY(transport().requests.isEmpty());
}

void AddonPlaybackTest::copiesComeFromAnAddonThatAllowsThem()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QCOMPARE(ModeServiceFixture::outcomeOf(m_resolver->downloadUrl(song()))->failure().kind,
             FailureKind::NotAvailable);

    QCOMPARE(add(kSecond, QStringLiteral("key b"), R"(,"download")"), AddOutcome::Added);
    transport().requests.clear();
    transport().script(kMatch, offers("a/1"));
    transport().script(QStringLiteral("/v1/stream/a/1"), FakeHttpTransport::ok({}));
    const auto address = ModeServiceFixture::outcomeOf(m_resolver->downloadUrl(song()));
    QVERIFY(address && address->isOk());
    QCOMPARE(address->value().toString(QUrl::FullyEncoded),
             QStringLiteral("https://second.example.test/v1/download/a%2F1?access_token=key%20b"));
    for (const lmp::core::net::HttpRequest& request : transport().requests) {
        QCOMPARE(request.url.host(), QUrl(kSecond).host());
    }
}

void AddonPlaybackTest::aRadioAddonPlaysOnlyItsStations()
{
    const lmp::core::addon::FoundAddon radio{QStringLiteral("Radio"), kFirst,
                                             AddonAbility::Stations | AddonAbility::Stream, {}, false};
    QCOMPARE(ModeServiceFixture::outcomeOf(m_modes->addons.add(radio, {})).value_or(AddOutcome::Busy),
             AddOutcome::Added);
    transport().requests.clear();
    QCOMPARE(resolve().failure().kind, FailureKind::NotAvailable);
    QVERIFY(transport().requests.isEmpty());

    Track station = song();
    station.sourceUrl = lmp::core::addon::addonSongSourceUrl({m_modes->addons.addons().first().id, QStringLiteral("s1"),
                                                              lmp::core::addon::AddonSongKind::Station});
    transport().script(QStringLiteral("/v1/stream/s1"), FakeHttpTransport::ok({}));
    const Result<TrackSource> source = finished(m_resolver->resolve(station));
    QVERIFY(source.isOk());
    QCOMPARE(source.value().url.toString(), kFirst + QStringLiteral("/v1/stream/s1"));
    QVERIFY(transport().requests.last().header("Authorization").isEmpty());
    QCOMPARE(transport().requests.size(), 1);
}

void AddonPlaybackTest::anAddonThatPreparesNothingIsOnlySearched()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    m_modes->addons.setManifest(m_modes->addons.addons().first().id, {QStringLiteral("Example"), 1, PlaysAnySong});
    transport().requests.clear();
    transport().script(kMatch, offers("a"));
    m_resolver->prepare(song());
    QTRY_COMPARE(transport().requestCount(kMatch), 1);

    // Playing it then needs no search.
    transport().script(QStringLiteral("/v1/stream/a"), FakeHttpTransport::ok({}));
    QVERIFY(resolve().isOk());
    QCOMPARE(transport().requestCount(kMatch), 1);
    QCOMPARE(transport().requestCount(QStringLiteral("/v1/prepare/a")), 0);
}

QTEST_GUILESS_MAIN(AddonPlaybackTest)
#include "tst_addon_playback.moc"
