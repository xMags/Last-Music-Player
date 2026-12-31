#include <QObject>
#include <QTest>

#include <algorithm>
#include <deque>
#include <functional>
#include <random>
#include <optional>

#include "PlayerFixture.h"
#include "core/playback/QueueSnapshot.h"

using lmp::core::PlayerController;
using lmp::core::QueueEngine;
using lmp::core::QueueEntry;
using lmp::core::RepeatMode;
using lmp::core::Shuffle;
using lmp::core::Track;

namespace {

constexpr int SessionCount = 100;
constexpr int StepsPerSession = 60;
constexpr int SongCount = 14;

// Plays as a real one does: what it is told takes effect later, and it says so in order.
class SlowAudioPlayer final : public lmp::platform::IAudioPlayer {
public:
    quint64 open(const QUrl& source, bool autoplay, double startAtSeconds) override
    {
        m_source = source;
        m_state = State::Loading;
        m_wantsPlay = autoplay;
        m_position = startAtSeconds;
        m_pending.clear();
        const quint64 id = ++m_loadId;
        later(id, [this, id]() {
            emit durationChanged(id, Duration);
            report(id, m_wantsPlay ? State::Playing : State::Paused);
        });
        return id;
    }
    void play() override { setWantsPlay(true); }
    void pause() override { setWantsPlay(false); }
    void seek(double seconds) override { m_position = seconds; }
    void stop() override
    {
        m_pending.clear();
        m_state = State::Idle;
    }
    void setVolume(double) override {}
    void setOutputDevice(const QString&) override {}
    [[nodiscard]] quint64 currentLoadId() const override { return m_loadId; }
    [[nodiscard]] State state() const override { return m_state; }

    // Lets the oldest thing it was told take effect.
    bool work()
    {
        if (m_pending.empty()) {
            return false;
        }
        const std::function<void()> next = std::move(m_pending.front());
        m_pending.pop_front();
        next();
        return true;
    }

    void end()
    {
        if (m_state == State::Playing) {
            emit positionChanged(m_loadId, Duration);
            report(m_loadId, State::Ended);
        }
    }

    void fail()
    {
        if (m_state == State::Idle || m_state == State::Error) {
            return;
        }
        m_pending.clear();
        const quint64 id = m_loadId;
        emit errorOccurred(id, ErrorKind::Decode, QStringLiteral("unreadable"));
        report(id, State::Error);
    }

    [[nodiscard]] QString openTitle() const { return QFileInfo(m_source.toLocalFile()).completeBaseName(); }

private:
    static constexpr double Duration = 200.0;

    void later(quint64 id, std::function<void()> action)
    {
        m_pending.push_back([this, id, action = std::move(action)]() {
            if (id == m_loadId) {
                action();
            }
        });
    }

    void setWantsPlay(bool wantsPlay)
    {
        m_wantsPlay = wantsPlay;
        if (m_state == State::Loading || m_state == State::Idle || m_state == State::Error) {
            return;
        }
        const quint64 id = m_loadId;
        later(id, [this, id, wantsPlay]() { report(id, wantsPlay ? State::Playing : State::Paused); });
    }

    void report(quint64 id, State state)
    {
        if (id == m_loadId) {
            m_state = state;
            emit stateChanged(id, state);
        }
    }

    QUrl m_source;
    std::deque<std::function<void()>> m_pending;
    quint64 m_loadId = 0;
    State m_state = State::Idle;
    bool m_wantsPlay = false;
    double m_position = 0.0;
};

[[nodiscard]] QStringList sorted(QStringList titles)
{
    titles.sort();
    return titles;
}

[[nodiscard]] QStringList titlesOf(const QList<QueueEntry>& entries)
{
    QStringList titles;
    for (const QueueEntry& entry : entries) {
        titles.append(entry.track.title);
    }
    return titles;
}

// One listener pressing buttons at random, with the checks that hold after every press.
class RandomListener {
public:
    explicit RandomListener(std::uint32_t seed)
        : m_random(seed)
        , m_player(lmp::core::PlayerControllerServices{m_audio, m_fixture.settings, m_fixture.tracks,
                                                       m_fixture.resolver, m_fixture.clock},
                   QueueEngine(), seededRandom(seed))
    {
        for (int number = 0; number < SongCount; ++number) {
            m_songs.append(m_fixture.song(QStringLiteral("s%1").arg(number)));
        }
        m_fixture.resolver.deferred = true;
    }

    // What went wrong, or an empty text.
    [[nodiscard]] QString step()
    {
        const QString press = pressSomething();
        m_presses.append(press);
        if (!m_problem.isEmpty()) {
            return m_problem;
        }
        return checkQueue();
    }

    // Everything under way finishes; what is left must agree with what was asked.
    [[nodiscard]] QString finish()
    {
        for (int round = 0; round < 200 && letSomethingHappen(); ++round) {
        }
        const bool plays = m_player.state() == PlayerController::State::Playing;
        const bool soundPlays = m_audio.state() == lmp::platform::IAudioPlayer::State::Playing;
        if (m_player.state() == PlayerController::State::Loading) {
            return QStringLiteral("still loading with nothing under way");
        }
        if (plays != soundPlays) {
            return QStringLiteral("shows %1 while the sound %2")
                .arg(plays ? QStringLiteral("playing") : QStringLiteral("paused"),
                     soundPlays ? QStringLiteral("plays") : QStringLiteral("rests"));
        }
        if (soundPlays && (!m_player.currentTrack() || m_player.currentTrack()->title != m_audio.openTitle())) {
            return QStringLiteral("shows another song than the one that plays");
        }
        if (m_expectsPlay && *m_expectsPlay != plays) {
            return QStringLiteral("the last press asked to %1").arg(*m_expectsPlay ? QStringLiteral("play") : QStringLiteral("pause"));
        }
        return {};
    }

    [[nodiscard]] QString presses() const { return m_presses.join(QStringLiteral(" ")); }

private:
    [[nodiscard]] int pick(int count) { return std::uniform_int_distribution<int>(0, count - 1)(m_random); }

    [[nodiscard]] QList<Track> someSongs(int most)
    {
        QList<Track> songs;
        for (int count = 1 + pick(most); count > 0; --count) {
            const Track& song = m_songs.at(pick(SongCount));
            if (std::ranges::find(songs, song.title, &Track::title) == songs.end()) {
                songs.append(song);
            }
        }
        return songs;
    }

    bool letSomethingHappen()
    {
        if (m_answered < m_fixture.resolver.calls) {
            m_fixture.resolver.finish(static_cast<std::size_t>(m_answered++));
            return true;
        }
        const bool worked = m_audio.work();
        settle();
        return worked;
    }

    QString pressSomething()
    {
        const QStringList before = visibleTitles(m_player);
        const int rows = static_cast<int>(before.size());
        switch (pick(20)) {
        case 0: {
            const QList<Track> songs = someSongs(8);
            const Shuffle shuffle = pick(3) == 0 ? Shuffle::On : Shuffle::Off;
            m_player.playInContext(songs.at(pick(static_cast<int>(songs.size()))), songs, shuffle);
            m_expectsPlay = true;
            return QStringLiteral("play-list");
        }
        case 1: {
            const QList<Track> songs = someSongs(3);
            const bool wasEmpty = !m_player.currentTrack();
            m_player.playNext(songs);
            if (!wasEmpty) {
                expect(visibleTitles(m_player).mid(0, songs.size()) == titlesOfTracks(songs), "Play next is not next");
            }
            return QStringLiteral("play-next");
        }
        case 2:
            m_player.addToQueue(someSongs(3));
            return QStringLiteral("add");
        case 3:
        case 4:
        case 5:
            if (m_player.currentTrack()) {
                m_expectsPlay = !m_player.playingOrStarting();
            }
            m_player.togglePlay();
            return QStringLiteral("toggle");
        case 6:
            m_player.pause();
            m_expectsPlay = false;
            return QStringLiteral("pause");
        case 7:
        case 8:
            m_player.next();
            m_expectsPlay.reset();
            if (rows > 0 && m_player.currentTrack()) {
                expect(m_player.currentTrack()->title == before.first(), "Next did not play the next row");
            }
            return QStringLiteral("next");
        case 9:
            m_player.previous();
            m_expectsPlay.reset();
            return QStringLiteral("previous");
        case 10:
            // On mixes in the songs already played too, so there may be more, never fewer.
            m_player.setShuffle(pick(2) == 0 ? Shuffle::On : Shuffle::Off);
            for (const QString& title : before) {
                expect(visibleTitles(m_player).contains(title), "Shuffle lost a song");
            }
            return QStringLiteral("shuffle");
        case 11:
            m_player.setRepeatMode(static_cast<RepeatMode>(pick(3)));
            return QStringLiteral("repeat");
        case 12:
        case 13:
            if (rows > 0 && everySongIsThereOnce()) {
                const int from = pick(rows);
                const int to = pick(rows);
                m_player.moveVisibleEntryTo(from, to);
                QStringList moved = before;
                moved.move(from, to);
                expect(visibleTitles(m_player) == moved,
                       "Moving a row gave another order; from " + QByteArray::number(from) + " to "
                           + QByteArray::number(to) + " in " + before.join(u',').toLatin1());
            }
            return QStringLiteral("move");
        case 14:
            if (rows > 0 && everySongIsThereOnce()) {
                const int row = pick(rows);
                m_player.removeVisibleEntry(row);
                QStringList left = before;
                left.removeAt(row);
                expect(visibleTitles(m_player) == left, 
                       "Removing a row changed other rows; row " + QByteArray::number(row) + " of "
                           + before.join(u',').toLatin1());
            }
            return QStringLiteral("remove");
        case 15:
            if (rows > 0) {
                const int row = pick(rows);
                m_player.playVisibleQueueEntry(row);
                expect(m_player.currentTrack() && m_player.currentTrack()->title == before.at(row),
                       "Another row started");
                m_expectsPlay = true;
            }
            return QStringLiteral("play-row");
        case 16:
            m_player.appendAutoplayTracks(someSongs(4), false);
            return QStringLiteral("autoplay");
        case 17:
            m_audio.end();
            settle();
            m_expectsPlay.reset();
            return QStringLiteral("song-ends");
        case 18:
            if (pick(3) == 0) {
                m_audio.fail();
                settle();
                m_fixture.clock.advance(1000);
                m_expectsPlay.reset();
                return QStringLiteral("song-fails");
            }
            return QStringLiteral("nothing");
        default:
            letSomethingHappen();
            return QStringLiteral("time-passes");
        }
    }

    [[nodiscard]] static QStringList titlesOfTracks(const QList<Track>& tracks)
    {
        QStringList titles;
        for (const Track& track : tracks) {
            titles.append(track.title);
        }
        return titles;
    }

    // A list holds each song once, so an edit may merge one that is also queued.
    [[nodiscard]] bool everySongIsThereOnce() const
    {
        const QStringList titles = visibleTitles(m_player);
        return QSet<QString>(titles.cbegin(), titles.cend()).size() == titles.size();
    }

    [[nodiscard]] QString checkQueue() const
    {
        // Saved and read again, the queue goes on with the same songs.
        const QueueEngine& queue = m_player.queue();
        const lmp::core::QueueSnapshot saved =
            lmp::core::QueueSnapshot::fromJson(queue.snapshot(lmp::core::QueueSnapshotLimits{}).toJson());
        const QueueEngine restored = QueueEngine::restored(saved, m_player.shuffle(), m_player.repeatMode());
        if (titlesOf(restored.visibleQueue()) != titlesOf(queue.visibleQueue())) {
            return QStringLiteral("a restart would give another queue: %1 instead of %2")
                .arg(titlesOf(restored.visibleQueue()).join(','), titlesOf(queue.visibleQueue()).join(','));
        }
        if (m_player.repeatMode() != RepeatMode::All && queue.upcomingCount() != queue.visibleQueue().size()) {
            return QStringLiteral("counts another number of songs to come than it lists");
        }
        return {};
    }

    void expect(bool holds, const QByteArray& problem)
    {
        if (!holds && m_problem.isEmpty()) {
            m_problem = QString::fromLatin1(problem) + QStringLiteral(" repeat %1 shuffle %2 index %3 ").arg(static_cast<int>(m_player.repeatMode())).arg(m_player.queue().state().shuffle).arg(m_player.queue().state().contextIndex) + QStringLiteral("; now ")
                + visibleTitles(m_player).join(QLatin1Char(','));
        }
    }

    std::mt19937 m_random;
    PlayerFixture m_fixture;
    SlowAudioPlayer m_audio;
    PlayerController m_player;
    QList<Track> m_songs;
    int m_answered = 0;
    std::optional<bool> m_expectsPlay;
    QString m_problem;
    QStringList m_presses;
};

} // namespace

// The player under many random presses, quicker than songs open.
class PlayerRandomUseTest : public QObject {
    Q_OBJECT

private slots:
    void anyOrderOfPressesLeavesItInOrder();
};

void PlayerRandomUseTest::anyOrderOfPressesLeavesItInOrder()
{
    QHash<QString, int> problems;
    for (int session = 0; session < SessionCount; ++session) {
        RandomListener listener(static_cast<std::uint32_t>(session));
        QString problem;
        for (int step = 0; step < StepsPerSession && problem.isEmpty(); ++step) {
            problem = listener.step();
        }
        if (problem.isEmpty()) {
            problem = listener.finish();
        }
        if (!problem.isEmpty() && ++problems[problem.section(u';', 0, 0).section(u':', 0, 0)] <= 2) {
            qWarning("session %d: %s\n  after %s", session, qPrintable(problem), qPrintable(listener.presses()));
        }
    }
    for (auto problem = problems.cbegin(); problem != problems.cend(); ++problem) {
        qWarning("%d sessions: %s", problem.value(), qPrintable(problem.key()));
    }
    QVERIFY(problems.isEmpty());
}

QTEST_GUILESS_MAIN(PlayerRandomUseTest)
#include "tst_player_random_use.moc"
