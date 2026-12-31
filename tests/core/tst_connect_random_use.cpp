#include <QHash>
#include <QObject>
#include <QTest>

#include <array>
#include <memory>
#include <random>

#include "FakeConnectServer.h"
#include "PlayerFixture.h"
#include "SlowAudioPlayer.h"
#include "core/connect/ConnectClient.h"
#include "core/connect/ConnectSync.h"

using lmp::core::PlayerController;
using lmp::core::QueueEngine;
using lmp::core::QueueEntry;
using lmp::core::RepeatMode;
using lmp::core::Shuffle;
using lmp::core::Track;
using lmp::core::connect::ConnectClient;
using lmp::core::connect::ConnectSync;

namespace {

constexpr int SessionCount = 20;
constexpr int StepsPerSession = 40;
constexpr int DeviceCount = 2;
constexpr int SongCount = 12;

[[nodiscard]] Track songNumbered(int number)
{
    const QString id = QStringLiteral("s%1").arg(number);
    Track track;
    track.title = id;
    track.artist = QStringLiteral("Artist");
    track.sourceKind = QStringLiteral("remote");
    track.origin = QStringLiteral("account");
    track.sourceTag = QStringLiteral("example-source");
    track.remoteId = id;
    track.sourceUrl = QStringLiteral("https://music.example.test/t/") + id;
    track.durationSeconds = 200.0;
    return track;
}

[[nodiscard]] QString nameOf(int device)
{
    return QStringLiteral("device-000%1").arg(device + 1);
}

[[nodiscard]] QStringList titlesOf(const QList<Track>& tracks)
{
    QStringList titles;
    for (const Track& track : tracks) {
        titles.append(track.title);
    }
    return titles;
}

// What a device's player bar and Up Next show.
struct Shown {
    QString song;
    QStringList upcoming;
    bool isPlaying = false;
    bool isShuffled = false;
    int repeatMode = 0;
    int volume = 0;

    friend bool operator==(const Shown&, const Shown&) = default;

    [[nodiscard]] QString text() const
    {
        return QStringLiteral("[%1 %2, next %3, shuffle %4 repeat %5 volume %6]")
            .arg(song.isEmpty() ? QStringLiteral("nothing") : song,
                 isPlaying ? QStringLiteral("playing") : QStringLiteral("paused"), upcoming.join(u','))
            .arg(isShuffled)
            .arg(repeatMode)
            .arg(volume);
    }
};

// One running app: the player, its link and the sync between them.
class LinkedDevice {
public:
    LinkedDevice(FakePlaybackClock& clock, const QString& deviceId, std::uint32_t seed)
        : player(lmp::core::PlayerControllerServices{audio, m_fixture.settings, m_fixture.tracks, m_fixture.resolver, clock},
                 QueueEngine(), seededRandom(seed))
        , harness(clock, deviceId)
        , sync({.client = *harness.client, .player = player, .clock = clock, .castDeviceName = {}})
    {
    }

    [[nodiscard]] Shown shown() const
    {
        if (sync.isRemote()) {
            const ConnectSync::RemoteView& remote = sync.remote();
            return {.song = remote.track ? remote.track->title : QString(),
                    .upcoming = titlesOf(remote.upcoming),
                    .isPlaying = remote.playing,
                    .isShuffled = remote.shuffle,
                    .repeatMode = remote.repeatMode,
                    .volume = remote.volume};
        }
        return {.song = player.currentTrack() ? player.currentTrack()->title : QString(),
                .upcoming = visibleTitles(player),
                .isPlaying = player.playingOrStarting(),
                .isShuffled = player.shuffle() == Shuffle::On,
                .repeatMode = static_cast<int>(player.repeatMode()),
                .volume = qRound(player.volume() * 100.0)};
    }

    [[nodiscard]] bool isHeard() const { return audio.state() == lmp::platform::IAudioPlayer::State::Playing; }

private:
    PlayerFixture m_fixture;

public:
    SlowAudioPlayer audio;
    PlayerController player;
    ConnectHarness harness;
    ConnectSync sync;
};

// Two devices of one account, used at random.
class RandomHousehold {
public:
    // With `isCalm` everything arrives before the next press, so that each press can be checked by itself.
    RandomHousehold(std::uint32_t seed, bool isCalm)
        : m_random(seed)
        , m_isCalm(isCalm)
        , m_server(m_clock)
    {
        for (int index = 0; index < DeviceCount; ++index) {
            m_devices.at(index) = std::make_unique<LinkedDevice>(m_clock, nameOf(index), seed + index);
            m_server.add(m_devices.at(index)->harness, nameOf(index));
            m_devices.at(index)->harness.client->start();
        }
        letEverythingArrive();
    }

    [[nodiscard]] QString step()
    {
        if (!m_isCalm) {
            pressAnything();
            for (int moves = pick(5); moves > 0; --moves) {
                letSomethingArrive();
            }
            return {};
        }
        const QString problem = pressAndCheck();
        return problem.isEmpty() ? checkAgreement() : problem;
    }

    [[nodiscard]] QString finish()
    {
        for (const std::unique_ptr<LinkedDevice>& device : m_devices) {
            device->harness.client->start();
        }
        letEverythingArrive();
        const QString problem = checkAgreement();
        return problem.isEmpty() ? checkASongStartedMeanwhile() : problem;
    }

    [[nodiscard]] QString presses() const { return m_presses.join(u' '); }

private:
    [[nodiscard]] int pick(int count) { return std::uniform_int_distribution<int>(0, count - 1)(m_random); }

    [[nodiscard]] QList<Track> someSongs(int most)
    {
        QList<Track> songs;
        const int first = pick(SongCount);
        for (int count = 1 + pick(most); count > 0; --count) {
            songs.append(songNumbered((first + count) % SongCount));
        }
        return songs;
    }

    void note(int device, const QString& press) { m_presses.append(QString::number(device + 1) + u':' + press); }

    void pressAnything()
    {
        const int index = pick(DeviceCount);
        switch (pick(12)) {
        case 0:
        case 1:
            playList(index);
            return;
        case 2:
        case 3:
            toggle(index);
            return;
        case 4:
            next(index);
            return;
        case 5:
            playOn(index, pick(DeviceCount));
            return;
        case 6:
            changeSettings(index);
            return;
        case 7:
            editUpcoming(index);
            return;
        case 8:
            if (pick(3) == 0) {
                breakLink(index);
            }
            return;
        case 9:
            if (pick(3) == 0) {
                signOutOrIn(index);
            }
            return;
        case 10:
            m_devices.at(index)->audio.end();
            settle();
            note(index, QStringLiteral("song-ends"));
            return;
        default:
            passTime(500);
            note(index, QStringLiteral("time"));
            return;
        }
    }

    [[nodiscard]] QString pressAndCheck()
    {
        const int index = pick(DeviceCount);
        LinkedDevice& device = *m_devices.at(index);
        const Shown before = device.shown();
        switch (pick(6)) {
        case 0: {
            const QString song = playList(index);
            letEverythingArrive();
            const bool plays = !device.sync.isRemote() && device.isHeard() && device.shown().song == song;
            return plays ? QString() : QStringLiteral("a song started here does not play here; ") + device.shown().text();
        }
        case 1: {
            toggle(index);
            letEverythingArrive();
            const Shown after = device.shown();
            const bool isRight = after.song == before.song && after.isPlaying == (!before.song.isEmpty() && !before.isPlaying);
            return isRight ? QString() : changed("play or pause did something else", before, after);
        }
        case 2: {
            next(index);
            letEverythingArrive();
            const Shown after = device.shown();
            const bool isRight = before.upcoming.isEmpty() || after.song == before.upcoming.first();
            return isRight ? QString() : changed("Next played another song than the next", before, after);
        }
        case 3: {
            const int target = pick(DeviceCount);
            const LinkedDevice& chosen = *m_devices.at(target);
            const bool isAlreadyThere = m_server.activeDevice() == nameOf(target);
            const bool isMove = !(target == index && !device.sync.isRemote());
            playOn(index, target);
            letEverythingArrive();
            if (before.song.isEmpty() || !isMove) {
                return {};
            }
            const QStringList upcoming = isAlreadyThere ? before.upcoming : movedList(before);
            const Shown after = chosen.shown();
            const bool isRight = !chosen.sync.isRemote() && chosen.isHeard() && after.song == before.song
                && after.upcoming == upcoming;
            return isRight ? QString() : changed("moving playback changed it", before, after);
        }
        case 4: {
            changeSettings(index);
            letEverythingArrive();
            const Shown after = device.shown();
            const bool isRight = after.song == before.song && after.isPlaying == before.isPlaying;
            return isRight ? QString() : changed("a setting changed what plays", before, after);
        }
        default: {
            editUpcoming(index);
            letEverythingArrive();
            const Shown after = device.shown();
            const bool isRight = after.song == before.song && after.isPlaying == before.isPlaying;
            return isRight ? QString() : changed("editing Up Next changed what plays", before, after);
        }
        }
    }

    // A list that moves holds each song once.
    [[nodiscard]] static QStringList movedList(const Shown& shown)
    {
        QStringList songs = shown.upcoming;
        songs.removeAll(shown.song);
        songs.removeDuplicates();
        return songs;
    }

    [[nodiscard]] static QString changed(const char* problem, const Shown& before, const Shown& after)
    {
        return QString::fromLatin1(problem) + QStringLiteral("; ") + before.text() + QStringLiteral(" became ") + after.text();
    }

    QString playList(int index)
    {
        const QList<Track> songs = someSongs(6);
        const Track& song = songs.at(pick(static_cast<int>(songs.size())));
        m_devices.at(index)->player.playInContext(song, songs);
        note(index, QStringLiteral("play-") + song.title);
        return song.title;
    }

    void toggle(int index)
    {
        LinkedDevice& device = *m_devices.at(index);
        if (device.sync.isRemote()) {
            device.sync.remoteTogglePlay();
        } else {
            device.player.togglePlay();
        }
        note(index, QStringLiteral("toggle"));
    }

    void next(int index)
    {
        LinkedDevice& device = *m_devices.at(index);
        if (device.sync.isRemote()) {
            device.sync.remoteNext();
        } else {
            device.player.next();
        }
        note(index, QStringLiteral("next"));
    }

    void playOn(int index, int target)
    {
        m_devices.at(index)->sync.playOn(nameOf(target));
        note(index, QStringLiteral("play-on-%1").arg(target + 1));
    }

    void changeSettings(int index)
    {
        LinkedDevice& device = *m_devices.at(index);
        const int value = pick(3);
        const bool isRemote = device.sync.isRemote();
        switch (pick(3)) {
        case 0:
            isRemote ? device.sync.remoteSetVolume(value * 30) : device.player.setVolume(value * 0.3);
            note(index, QStringLiteral("volume"));
            return;
        case 1:
            isRemote ? device.sync.remoteSetShuffle(value == 0)
                     : device.player.setShuffle(value == 0 ? Shuffle::On : Shuffle::Off);
            note(index, QStringLiteral("shuffle"));
            return;
        default:
            isRemote ? device.sync.remoteSetRepeatMode(value) : device.player.setRepeatMode(static_cast<RepeatMode>(value));
            note(index, QStringLiteral("repeat"));
            return;
        }
    }

    void editUpcoming(int index)
    {
        LinkedDevice& device = *m_devices.at(index);
        const bool isRemote = device.sync.isRemote();
        if (pick(4) == 0) {
            isRemote ? device.sync.remoteClearUpcoming() : device.player.commitVisibleOrder({});
            note(index, QStringLiteral("clear"));
        } else if (!isRemote && device.player.currentTrack()) {
            device.player.playNext(someSongs(2));
            note(index, QStringLiteral("play-next"));
        }
    }

    void breakLink(int index)
    {
        m_server.breakLink(index);
        settle();
        note(index, QStringLiteral("link-breaks"));
    }

    void signOutOrIn(int index)
    {
        ConnectClient& client = *m_devices.at(index)->harness.client;
        if (client.status() == ConnectClient::Status::Open) {
            client.stop();
            m_server.leaveAfterReading(index);
            note(index, QStringLiteral("signs-out"));
        } else {
            client.start();
            note(index, QStringLiteral("signs-in"));
        }
        settle();
    }

    void passTime(int milliseconds)
    {
        m_clock.advance(static_cast<std::uint64_t>(milliseconds));
        for (const std::unique_ptr<LinkedDevice>& device : m_devices) {
            device->audio.playFor(milliseconds / 1000.0);
        }
        m_server.keepAlive();
        settle();
    }

    bool letSomethingArrive()
    {
        const int index = pick(DeviceCount);
        settle();
        switch (pick(3)) {
        case 0:
            return m_server.receive(index);
        case 1:
            return m_server.deliver(index);
        default:
            return m_devices.at(index)->audio.work();
        }
    }

    void letEverythingArrive()
    {
        // Longer than a claim waits for its answer, and than a reconnect does.
        constexpr int Rounds = 40;
        constexpr int RoundMilliseconds = 250;
        for (int round = 0; round < Rounds; ++round) {
            bool isBusy = true;
            while (isBusy) {
                settle();
                isBusy = false;
                for (int index = 0; index < DeviceCount; ++index) {
                    isBusy = m_server.receive(index) || isBusy;
                    isBusy = m_server.deliver(index) || isBusy;
                    isBusy = m_devices.at(index)->audio.work() || isBusy;
                }
            }
            passTime(RoundMilliseconds);
        }
    }

    // A song started on one device plays there, whatever the other one still reports.
    [[nodiscard]] QString checkASongStartedMeanwhile()
    {
        for (int round = 0; round < DeviceCount; ++round) {
            const int other = 1 - round;
            playList(other);
            letEverythingArrive();
            // One report is due, the next one is on its way.
            changeSettings(other);
            passTime(200);
            m_server.receive(other);
            const QString song = playList(round);
            letEverythingArrive();
            const LinkedDevice& device = *m_devices.at(round);
            if (device.sync.isRemote() || !device.isHeard() || device.shown().song != song) {
                return QStringLiteral("a song started here gave way to an old report; ") + device.shown().text();
            }
            if (const QString problem = checkAgreement(); !problem.isEmpty()) {
                return problem;
            }
        }
        return {};
    }

    [[nodiscard]] QString checkAgreement() const
    {
        const LinkedDevice& first = *m_devices.front();
        const LinkedDevice& second = *m_devices.back();
        const QString both = first.shown().text() + QStringLiteral(" and ") + second.shown().text();
        if (first.isHeard() && second.isHeard()) {
            return QStringLiteral("both devices play at once; ") + both;
        }
        for (const std::unique_ptr<LinkedDevice>& device : m_devices) {
            if (device->harness.client->status() != ConnectClient::Status::Open) {
                return QStringLiteral("a device never linked up again; ") + both;
            }
            if (device->isHeard() != device->player.playingOrStarting()) {
                return QStringLiteral("a player shows something else than it does; ") + both;
            }
            if (device->isHeard() && device->sync.isRemote()) {
                return QStringLiteral("a remote plays; ") + both;
            }
        }
        if (m_server.activeDevice().isEmpty()) {
            return first.isHeard() || second.isHeard() ? QStringLiteral("a device plays unannounced; ") + both : QString();
        }
        if (first.sync.isRemote() == second.sync.isRemote()) {
            return QStringLiteral("not exactly one device is the remote; ") + both;
        }
        return first.shown() == second.shown() ? QString() : QStringLiteral("the devices show different things; ") + both;
    }

    std::mt19937 m_random;
    bool m_isCalm;
    FakePlaybackClock m_clock;
    FakeConnectServer m_server;
    std::array<std::unique_ptr<LinkedDevice>, DeviceCount> m_devices;
    QStringList m_presses;
};

} // namespace

// Two devices of one account, with buttons pressed on both, messages that
// cross on the way and links that break.
class ConnectRandomUseTest : public QObject {
    Q_OBJECT

private slots:
    void everyPressDoesWhatItSays() { useAtRandom(true); }
    void crossingMessagesLeaveTheDevicesAgreed() { useAtRandom(false); }

private:
    static void useAtRandom(bool isCalm);
};

void ConnectRandomUseTest::useAtRandom(bool isCalm)
{
    QHash<QString, int> problems;
    for (int session = 0; session < SessionCount; ++session) {
        RandomHousehold household(static_cast<std::uint32_t>(session), isCalm);
        QString problem;
        for (int step = 0; step < StepsPerSession && problem.isEmpty(); ++step) {
            problem = household.step();
        }
        if (problem.isEmpty()) {
            problem = household.finish();
        }
        if (!problem.isEmpty() && ++problems[problem.section(u';', 0, 0)] <= 2) {
            qWarning("session %d: %s\n  after %s", session, qPrintable(problem), qPrintable(household.presses()));
        }
    }
    for (auto problem = problems.cbegin(); problem != problems.cend(); ++problem) {
        qWarning("%d sessions: %s", problem.value(), qPrintable(problem.key()));
    }
    QVERIFY(problems.isEmpty());
}

QTEST_GUILESS_MAIN(ConnectRandomUseTest)
#include "tst_connect_random_use.moc"
