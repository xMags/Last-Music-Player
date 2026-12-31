#include <QCoreApplication>
#include <QHash>
#include <QObject>
#include <QTest>
#include <QThreadPool>

#include <optional>
#include <random>

#include "FakeMusicService.h"
#include "FakePlaybackClock.h"
#include "ModeServiceFixture.h"
#include "core/account/AccountLibraryEditor.h"
#include "core/account/MusicSyncService.h"
#include "core/db/AccountOutboxRepository.h"

using lmp::core::Track;
using lmp::core::account::AccountLibraryEditor;
using lmp::core::account::MusicSyncService;
using lmp::test::FakeMusicService;

namespace {

constexpr int SessionCount = 60;
constexpr int StepsPerSession = 50;
constexpr int SongCount = 8;
constexpr int PlaylistCount = 3;
const QString Owner = QStringLiteral("owner-a");

// What the connection does to a session's requests.
enum class Connection { Good, Bad };

[[nodiscard]] Track songNumber(int number)
{
    Track song;
    song.remoteId = QStringLiteral("s%1").arg(number);
    song.title = QStringLiteral("Song %1").arg(number);
    song.artist = QStringLiteral("Mira Sol");
    song.sourceKind = QStringLiteral("remote");
    song.origin = QStringLiteral("account");
    song.sourceUrl = QStringLiteral("https://music.example.test/t/") + song.remoteId;
    song.durationSeconds = 100;
    return song;
}

[[nodiscard]] QStringList idsOf(const QList<Track>& songs)
{
    QStringList ids;
    for (const Track& song : songs) {
        ids.append(song.remoteId);
    }
    return ids;
}

// One listener changing the account's library at random, while the service
// answers late, fails or loses its answers.
class RandomLibraryUser {
public:
    RandomLibraryUser(std::uint32_t seed, Connection connection)
        : m_random(seed)
        , m_connection(connection)
        , m_outbox(m_modes.library.database())
    {
        openApp();
    }

    [[nodiscard]] bool start()
    {
        m_modes.modes.start();
        const bool isReady =
            m_modes.validate(Owner) && m_modes.modes.setMode(lmp::core::mode::SourceMode::Account);
        m_service.emplace(m_modes.session.transport);
        for (int number = 0; number < PlaylistCount; ++number) {
            createPlaylist({songNumber(number), songNumber(number + 1), songNumber(number + 2), songNumber(number + 3)});
        }
        settleEverything();
        return isReady && stored() == m_expected;
    }

    // What went wrong, or an empty text.
    [[nodiscard]] QString step()
    {
        m_presses.append(pressSomething());
        return checkLikes();
    }

    // The connection is good again: this PC and the service must agree.
    [[nodiscard]] QString finish()
    {
        m_connection = Connection::Good;
        settleEverything();
        (void)m_sync->sync();
        settleEverything();
        if (const QString problem = checkLikes(); !problem.isEmpty()) {
            return problem;
        }
        if (m_outbox.loadAccountPendingCounts(Owner).pendingLikes != 0) {
            return QStringLiteral("a like never reached the service");
        }
        if (m_service->liked != m_liked) {
            return QStringLiteral("the service holds other likes");
        }
        if (m_service->playedEvents.size() != m_plays) {
            return QStringLiteral("the service counted %1 of %2 plays").arg(m_service->playedEvents.size()).arg(m_plays);
        }
        if (stored() != m_service->playlists) {
            return QStringLiteral("this PC shows other playlists than the service");
        }
        if (m_expectsPlaylists && m_service->playlists != m_expected) {
            return QStringLiteral("a playlist edit was undone; ") + describe(m_service->playlists)
                + QStringLiteral(" instead of ") + describe(m_expected);
        }
        return {};
    }

    [[nodiscard]] QString presses() const { return m_presses.join(u' '); }

private:
    using Playlists = QMap<QString, FakeMusicService::Playlist>;

    void openApp()
    {
        const auto now = [] { return QStringLiteral("2026-08-24T10:00:00Z"); };
        m_sync.emplace(MusicSyncService::Dependencies{.transport = m_modes.session.client,
                                                      .session = m_modes.session.service,
                                                      .mode = m_modes.modes,
                                                      .accounts = m_modes.accounts,
                                                      .outbox = m_outbox,
                                                      .settings = m_modes.session.settings,
                                                      .gate = m_modes.session.gate,
                                                      .clock = m_clock,
                                                      .nowUtc = now});
        m_editor.emplace(AccountLibraryEditor::Dependencies{
            .client = m_modes.session.client,
            .session = m_modes.session.service,
            .mode = m_modes.modes,
            .accounts = m_modes.accounts,
            .outbox = m_outbox,
            .sync = *m_sync,
            .gate = m_modes.session.gate,
            .nowUtc = now,
            .newEventId = [this] { return QStringLiteral("event-%1").arg(++m_plays); }});
    }

    [[nodiscard]] int pick(int count) { return std::uniform_int_distribution<int>(0, count - 1)(m_random); }
    [[nodiscard]] Track someSong() { return songNumber(pick(SongCount)); }

    // Answers are read on other threads; they are waited for, so a session always runs the same.
    static void settle()
    {
        for (int round = 0; round < 4; ++round) {
            QThreadPool::globalInstance()->waitForDone();
            QCoreApplication::processEvents();
        }
    }

    [[nodiscard]] FakeMusicService::Fault someFault()
    {
        if (m_connection == Connection::Good || pick(3) != 0) {
            return FakeMusicService::Fault::None;
        }
        return pick(2) == 0 ? FakeMusicService::Fault::Busy : FakeMusicService::Fault::AnswerLost;
    }

    void settleEverything()
    {
        for (int round = 0; round < 400; ++round) {
            const bool worked = m_service->work();
            const bool delivered = m_service->deliver();
            settle();
            if (!worked && !delivered) {
                m_clock.advance(MusicSyncService::MutationDelay.count());
                settle();
                if (!m_service->work()) {
                    return;
                }
            }
        }
    }

    QString pressSomething()
    {
        switch (pick(14)) {
        case 0:
        case 1:
        case 2:
            return pressLike();
        case 3:
            (void)m_editor->recordAccountPlay(someSong(), 30);
            return QStringLiteral("play");
        case 4:
        case 5:
        case 6:
            return editPlaylist();
        case 7:
            if (m_connection == Connection::Bad && pick(3) == 0) {
                m_editor.reset();
                m_sync.reset();
                openApp();
                return QStringLiteral("restart");
            }
            (void)m_sync->requestSync(MusicSyncService::Lane::All);
            return QStringLiteral("sync");
        case 8:
            m_clock.advance(static_cast<std::uint64_t>(pick(3000)));
            return QStringLiteral("time-passes");
        case 9:
        case 10:
            (void)m_service->work(someFault());
            return QStringLiteral("service-works");
        default:
            (void)m_service->work(someFault());
            (void)m_service->deliver();
            settle();
            return QStringLiteral("answer");
        }
    }

    QString pressLike()
    {
        const Track song = someSong();
        const bool isLiked = !m_liked.contains(song.remoteId);
        (void)m_editor->setLiked(song, isLiked);
        if (isLiked) {
            m_liked.insert(song.remoteId);
        } else {
            m_liked.remove(song.remoteId);
        }
        return (isLiked ? QStringLiteral("like-") : QStringLiteral("unlike-")) + song.remoteId;
    }

    QString editPlaylist()
    {
        const Playlists shown = stored();
        m_expectsPlaylists = m_expectsPlaylists && m_connection == Connection::Good;
        if (shown.isEmpty() || pick(20) == 0) {
            createPlaylist({someSong()});
            return QStringLiteral("create");
        }
        const QString id = shown.keys().at(pick(static_cast<int>(shown.size())));
        const QString key = QString(AccountLibraryEditor::PlaylistKeyPrefix) + id;
        const auto expected = m_expected.find(id);
        switch (pick(12)) {
        case 0: {
            const QString name = QStringLiteral("Mix %1").arg(pick(100));
            (void)m_editor->renamePlaylist(key, name);
            if (expected != m_expected.end()) {
                expected->name = name;
            }
            return QStringLiteral("rename-") + id;
        }
        case 1:
            if (pick(3) != 0) {
                return QStringLiteral("nothing");
            }
            (void)m_editor->deletePlaylist(key);
            m_expected.remove(id);
            return QStringLiteral("delete-") + id;
        case 2:
        case 3:
        case 4:
        case 5: {
            const Track song = someSong();
            if (!shown.value(id).songs.contains(song.remoteId)) {
                return QStringLiteral("nothing");
            }
            (void)m_editor->removeFromPlaylist(key, {song});
            if (expected != m_expected.end()) {
                expected->songs.removeAll(song.remoteId);
            }
            return QStringLiteral("remove-%1-%2").arg(song.remoteId, id);
        }
        case 6:
        case 7:
        case 8:
            return reorder(id, key);
        default: {
            const Track song = someSong();
            (void)m_editor->addToPlaylist(key, song);
            if (expected != m_expected.end() && !expected->songs.contains(song.remoteId)) {
                expected->songs.append(song.remoteId);
            }
            return QStringLiteral("add-%1-%2").arg(song.remoteId, id);
        }
        }
    }

    void createPlaylist(const QList<Track>& songs)
    {
        (void)m_editor->createPlaylist(QStringLiteral("Mix"), songs);
        m_expected.insert(QStringLiteral("p%1").arg(++m_created), {QStringLiteral("Mix"), idsOf(songs)});
    }

    // The page moves the songs it shows, which may not have caught up with the last edits.
    QString reorder(const QString& id, const QString& key)
    {
        QList<Track> songs = m_modes.accounts.loadAccountPlaylistTracks(Owner, id);
        if (songs.size() < 2) {
            return QStringLiteral("nothing");
        }
        songs.move(pick(static_cast<int>(songs.size())), pick(static_cast<int>(songs.size())));
        (void)m_editor->replacePlaylist(key, songs);
        if (const auto expected = m_expected.find(id); expected != m_expected.end()) {
            expected->songs = inOrderOf(expected->songs, idsOf(songs));
        }
        return QStringLiteral("reorder-") + id;
    }

    // `songs` as they were moved: neither gone nor back, those the page did not show last.
    [[nodiscard]] static QStringList inOrderOf(const QStringList& songs, const QStringList& moved)
    {
        QStringList result;
        for (const QString& song : moved) {
            if (songs.contains(song)) {
                result.append(song);
            }
        }
        for (const QString& song : songs) {
            if (!moved.contains(song)) {
                result.append(song);
            }
        }
        return result;
    }

    [[nodiscard]] QString checkLikes() const
    {
        for (int number = 0; number < SongCount; ++number) {
            const Track song = songNumber(number);
            if (m_editor->isLiked(song) != m_liked.contains(song.remoteId)) {
                return QStringLiteral("a heart changed by itself; ") + song.remoteId;
            }
        }
        return {};
    }

    [[nodiscard]] Playlists stored() const
    {
        Playlists playlists;
        const auto library = m_modes.accounts.loadAccountLibrary(Owner);
        if (!library) {
            return playlists;
        }
        for (const lmp::core::db::AccountPlaylistSnapshot& playlist : library->playlists) {
            playlists.insert(playlist.playlistId, {playlist.name, playlist.remoteTrackIds});
        }
        return playlists;
    }

    [[nodiscard]] static QString describe(const Playlists& playlists)
    {
        QStringList parts;
        for (auto playlist = playlists.cbegin(); playlist != playlists.cend(); ++playlist) {
            parts.append(playlist.key() + u'=' + playlist->name + u'[' + playlist->songs.join(u',') + u']');
        }
        return parts.join(u' ');
    }

    std::mt19937 m_random;
    Connection m_connection;
    lmp::test::ModeServiceFixture m_modes;
    lmp::core::db::AccountOutboxRepository m_outbox;
    FakePlaybackClock m_clock;
    std::optional<FakeMusicService> m_service;
    int m_plays = 0;
    std::optional<MusicSyncService> m_sync;
    std::optional<AccountLibraryEditor> m_editor;

    // What the listener asked for.
    QSet<QString> m_liked;
    Playlists m_expected;
    int m_created = 0;
    // Only while every edit arrives: one that failed is reported and not made.
    bool m_expectsPlaylists = true;
    QStringList m_presses;
};

} // namespace

// The account library under many random edits, quicker than the service answers.
class AccountLibraryRandomUseTest : public QObject {
    Q_OBJECT

private slots:
    void anyOrderOfEditsReachesTheService();
};

void AccountLibraryRandomUseTest::anyOrderOfEditsReachesTheService()
{
    QHash<QString, int> problems;
    for (int session = 0; session < SessionCount; ++session) {
        RandomLibraryUser user(static_cast<std::uint32_t>(session),
                               session % 2 == 0 ? Connection::Good : Connection::Bad);
        QVERIFY(user.start());
        QString problem;
        for (int step = 0; step < StepsPerSession && problem.isEmpty(); ++step) {
            problem = user.step();
        }
        // Every fifth session ends as the app closes, with requests still under way.
        if (problem.isEmpty() && session % 5 != 0) {
            problem = user.finish();
        }
        if (!problem.isEmpty() && ++problems[problem.section(u';', 0, 0)] <= 2) {
            qWarning("session %d: %s\n  after %s", session, qPrintable(problem), qPrintable(user.presses()));
        }
    }
    for (auto problem = problems.cbegin(); problem != problems.cend(); ++problem) {
        qWarning("%d sessions: %s", problem.value(), qPrintable(problem.key()));
    }
    QVERIFY(problems.isEmpty());
}

QTEST_GUILESS_MAIN(AccountLibraryRandomUseTest)
#include "tst_account_library_random_use.moc"
