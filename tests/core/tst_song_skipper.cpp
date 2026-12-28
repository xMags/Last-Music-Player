#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "AddonsFixture.h"
#include "PlayerFixture.h"
#include "core/addon/SongSkipper.h"
#include "core/addon/SongTimeline.h"

using lmp::core::PlayerController;
using lmp::core::Track;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddonSkip;
using lmp::core::addon::AddonSongIdentity;
using lmp::core::addon::SongSkipper;
using lmp::core::addon::SongTimeline;
using lmp::test::AddonsFixture;
using lmp::test::FakeHttpTransport;

namespace {

const QString kSkips = QStringLiteral("/v1/skips/v1");
constexpr double kLength = 240.0;

FakeHttpTransport::Outcome introAndOutro()
{
    return FakeHttpTransport::ok(
        R"({"skips":[{"startMs":0,"endMs":20000},{"startMs":100000,"endMs":110000},{"startMs":220000,"endMs":240000}]})");
}

} // namespace

// Passing over the parts of a video that are not the song.
class SongSkipperTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void timesOfTheSongLeaveTheRestOut();
    void aVideoStartsAtItsMusic();
    void partsAreSkippedWhenPlaybackReachesThem();
    void goingIntoAPartPlaysIt();
    void theLastPartEndsTheSong();
    void anotherAddonsSongIsKnownOnceItPlays();
    void nothingIsAskedWhenSwitchedOff();
    void answersForAnotherSongAreDropped();
    void aVideoThatIsNearlyAllTalkIsLeftAlone();
    void theAccountsServerIsAskedInItsPlace();

private:
    void play(const Track& track);
    [[nodiscard]] FakeHttpTransport& transport() { return m_addons->transport(); }
    [[nodiscard]] FakeAudioPlayer& audio() { return m_playback->audio; }

    std::unique_ptr<AddonsFixture> m_addons;
    std::unique_ptr<PlayerFixture> m_playback;
    std::unique_ptr<PlayerController> m_player;
    std::unique_ptr<SongSkipper> m_skipper;
    QString m_addon;
    std::optional<AddonSongIdentity> m_found;
    bool m_isOn = true;
    QStringList m_askedServer;
    lmp::core::Result<QByteArray> m_serverAnswer = QByteArray();
};

void SongSkipperTest::init()
{
    m_skipper.reset();
    m_player.reset();
    m_addons = std::make_unique<AddonsFixture>();
    m_playback = std::make_unique<PlayerFixture>();
    m_player = m_playback->makeController();
    m_addon = m_addons->add(QStringLiteral("one.example.test"), AddonAbility::Skips);
    QVERIFY(!m_addon.isEmpty());
    m_addons->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | AddonAbility::Skips);
    m_found.reset();
    m_isOn = true;
    m_skipper = std::make_unique<SongSkipper>(SongSkipper::Dependencies{
        .player = *m_player,
        .mode = m_addons->modes,
        .addons = m_addons->addons,
        .client = m_addons->addonClient,
        .playedAs =
            [this](const Track& track) { return m_found ? m_found : lmp::core::addon::addonSongIdentity(track); },
        .askServer =
            [this](const QString& sourceUrl) {
                m_askedServer.append(sourceUrl);
                return QtFuture::makeReadyValueFuture(m_serverAnswer);
            },
        .isOn = [this] { return m_isOn; }});
}

void SongSkipperTest::play(const Track& track)
{
    Track video = track;
    video.durationSeconds = kLength;
    m_player->playTrack(video);
    settle();
}

void SongSkipperTest::timesOfTheSongLeaveTheRestOut()
{
    const SongTimeline whole;
    QVERIFY(whole.isWhole());
    QCOMPARE(whole.songTime(5000), 5000);
    QCOMPARE(whole.recordingTime(5000), 5000);

    const SongTimeline video({{0, 20000}, {100000, 110000}});
    QCOMPARE(video.skippedMs(), 30000);
    QCOMPARE(video.songTime(10000), 0);
    QCOMPARE(video.songTime(25000), 5000);
    QCOMPARE(video.songTime(105000), 80000);
    QCOMPARE(video.songTime(120000), 90000);
    for (const qint64 time : {qint64(0), qint64(5000), qint64(79999), qint64(80000), qint64(90000)}) {
        QCOMPARE(video.songTime(video.recordingTime(time)), time);
    }
    QCOMPARE(video.skipAt(0), std::optional(AddonSkip{0, 20000}));
    QVERIFY(!video.skipAt(20000));
}

void SongSkipperTest::aVideoStartsAtItsMusic()
{
    QSignalSpy changed(m_skipper.get(), &SongSkipper::timelineChanged);
    m_playback->resolver.deferred = true;
    transport().script(kSkips, introAndOutro());
    play(AddonsFixture::addonSong(m_addon, QStringLiteral("v1")));
    QCOMPARE(changed.count(), 1);
    // Known before the video was found: it opens there.
    m_playback->resolver.finish(0);
    QCOMPARE(audio().opens.last().startAtSeconds, 20.0);

    // The next song is a whole one again.
    play(m_playback->song(QStringLiteral("Mine")));
    QVERIFY(m_skipper->timeline().isWhole());
}

void SongSkipperTest::partsAreSkippedWhenPlaybackReachesThem()
{
    play(AddonsFixture::addonSong(m_addon, QStringLiteral("v1")));
    audio().start(kLength);
    audio().position(4.0);
    QVERIFY(transport().answer(kSkips, introAndOutro()));
    settle();
    // Late, but the talking is still on.
    QCOMPARE(audio().seeks, QList<double>{20.0});
    audio().position(99.9);
    QCOMPARE(audio().seeks.size(), 1);
    audio().position(100.2);
    QCOMPARE(audio().seeks.last(), 110.0);
    // The player lands a little too early: it plays on from there.
    audio().position(109.9);
    QCOMPARE(audio().seeks.size(), 2);

    // From the start again, the talking is passed over again.
    m_player->seek(0.0);
    QCOMPARE(audio().seeks.last(), 0.0);
    audio().position(0.1);
    QCOMPARE(audio().seeks.last(), 20.0);
}

void SongSkipperTest::goingIntoAPartPlaysIt()
{
    transport().script(kSkips, introAndOutro());
    play(AddonsFixture::addonSong(m_addon, QStringLiteral("v1")));
    audio().start(kLength);
    m_player->seek(105.0);
    audio().position(105.2);
    QCOMPARE(audio().seeks.last(), 105.0);
}

void SongSkipperTest::theLastPartEndsTheSong()
{
    transport().script(kSkips, introAndOutro());
    play(AddonsFixture::addonSong(m_addon, QStringLiteral("v1")));
    audio().start(kLength);
    audio().position(220.1);
    QCOMPARE(audio().seeks.last(), 239.75);
}

void SongSkipperTest::anotherAddonsSongIsKnownOnceItPlays()
{
    Track found = m_playback->song(QStringLiteral("Blue Sky"));
    play(found);
    QCOMPARE(transport().requestCount(kSkips), 0);
    m_found = AddonSongIdentity{m_addon, QStringLiteral("v1")};
    audio().start(kLength);
    QCOMPARE(transport().requestCount(kSkips), 1);
    m_player->togglePlay();
    audio().paused();
    audio().playing();
    QCOMPARE(transport().requestCount(kSkips), 1);
}

void SongSkipperTest::nothingIsAskedWhenSwitchedOff()
{
    m_isOn = false;
    const Track video = AddonsFixture::addonSong(m_addon, QStringLiteral("v1"));
    play(video);
    QCOMPARE(transport().requestCount(kSkips), 0);

    // Nor when the addon does not know such parts.
    m_isOn = true;
    m_addons->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    play(video);
    QCOMPARE(transport().requestCount(kSkips), 0);
}

void SongSkipperTest::answersForAnotherSongAreDropped()
{
    play(AddonsFixture::addonSong(m_addon, QStringLiteral("v1")));
    play(m_playback->song(QStringLiteral("Mine")));
    QVERIFY(transport().answer(kSkips, introAndOutro()));
    settle();
    QVERIFY(m_skipper->timeline().isWhole());
    QCOMPARE(m_player->positionSeconds(), 0.0);
}

void SongSkipperTest::aVideoThatIsNearlyAllTalkIsLeftAlone()
{
    transport().script(kSkips, FakeHttpTransport::ok(R"({"skips":[{"startMs":0,"endMs":230000}]})"));
    play(AddonsFixture::addonSong(m_addon, QStringLiteral("v1")));
    settle();
    QVERIFY(m_skipper->timeline().isWhole());
    QCOMPARE(m_player->positionSeconds(), 0.0);
}

void SongSkipperTest::theAccountsServerIsAskedInItsPlace()
{
    QVERIFY(m_addons->validate(QStringLiteral("owner-a")));
    QVERIFY(m_addons->modes.setMode(lmp::core::mode::SourceMode::Account));
    m_addons->modes.setAccountServerFeatures(QStringList{QStringLiteral("skips")});
    m_serverAnswer = QByteArray(R"({"skips":[{"startMs":0,"endMs":20000}]})");

    const Track video = AddonsFixture::addonSong(m_addon, QStringLiteral("v1"));
    play(video);
    settle();
    QCOMPARE(m_askedServer, QStringList{video.sourceUrl});
    QCOMPARE(transport().requestCount(kSkips), 0);
    QCOMPARE(m_skipper->timeline().skippedMs(), 20000);

    // A server that cannot tell leaves the song whole.
    m_serverAnswer = lmp::core::Failure::of(lmp::core::FailureKind::Server);
    play(AddonsFixture::addonSong(m_addon, QStringLiteral("v2")));
    settle();
    QCOMPARE(m_askedServer.size(), 2);
    QVERIFY(m_skipper->timeline().isWhole());
}

QTEST_GUILESS_MAIN(SongSkipperTest)
#include "tst_song_skipper.moc"
