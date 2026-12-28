#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QPromise>
#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <utility>

#include "AddonsFixture.h"
#include "TempLibrary.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/db/PodcastRepository.h"
#include "core/db/TrackRepository.h"
#include "core/library/UserDataOperationGate.h"
#include "core/podcasts/EpisodePlaces.h"
#include "core/podcasts/FollowedPodcasts.h"
#include "core/podcasts/NewEpisodes.h"
#include "core/podcasts/PodcastAccountSync.h"

using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::Track;
using lmp::core::catalog::CatalogItem;
using lmp::core::db::HeardEpisode;
using lmp::core::podcasts::EpisodePlace;
using lmp::core::podcasts::EpisodePlaces;
using lmp::core::podcasts::FollowedPodcasts;
using lmp::core::podcasts::NewEpisodes;
using lmp::core::podcasts::PodcastAccountSync;

namespace podcasts = lmp::core::podcasts;

namespace {

constexpr double kHour = 3600.0;

[[nodiscard]] Track serviceEpisode(const char* id, const QString& title)
{
    Track episode = lmp::core::catalog::trackOfServiceId(QStringLiteral("episode:") + QLatin1StringView(id)).value();
    episode.title = title;
    episode.artist = QStringLiteral("Daily Talk");
    episode.durationSeconds = kHour;
    return episode;
}

[[nodiscard]] CatalogItem servicePodcast(const char* id, const QString& name)
{
    return lmp::core::catalog::servicePodcast(
               {{QStringLiteral("id"), QLatin1StringView(id)}, {QStringLiteral("name"), name}})
        .value();
}

[[nodiscard]] QStringList titlesOf(const QList<Track>& tracks)
{
    QStringList titles;
    for (const Track& track : tracks) {
        titles.append(track.title);
    }
    return titles;
}

// Answers when the test says so.
struct Question {
    QString id;
    QJsonObject body;
    QPromise<PodcastAccountSync::Answer> promise;
};

} // namespace

// The followed podcasts, the places in their episodes, the new episodes, and
// how an account keeps them.
class PodcastsTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void aPlaceSaysWhereToGoOn();
    void aLookInsideIsNoStart();
    void aPlaceFollowsPlayback();
    void nearTheEndIsFinished();
    void episodesCanBeMarked();
    void eachAccountHasItsOwn();
    void signingOutForgetsTheAccounts();
    void deletingAllDataForgetsEverything();
    void nothingChangesDuringACleanUp();
    void theLaterPlaceWins();
    void podcastsAreFollowed();
    void newEpisodesComeFromThePages();
    void newEpisodesAreAskedOfASourceThatKnows();
    void theAccountHearsOfChanges();
    void whatTheAccountRefusesIsTakenBack();
    void theAccountsLibraryIsTakenIn();
    void anOlderLibraryDoesNotUndoAChange();
    void otherSourcesAreNotSent();

private:
    [[nodiscard]] QFuture<PodcastAccountSync::Answer> ask(const QString& id, const QByteArray& body = {});
    void answer(PodcastAccountSync::Answer answer);
    [[nodiscard]] std::unique_ptr<NewEpisodes> newEpisodes(bool sourceKnows);

    QDateTime m_now;
    QString m_account;
    std::vector<Question> m_questions;
    QStringList m_pagesRead;
    QHash<QString, Result<lmp::core::catalog::Detail>> m_pages;
    std::unique_ptr<TempLibrary> m_library;
    std::unique_ptr<lmp::core::db::PodcastRepository> m_rows;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<EpisodePlaces> m_places;
    std::unique_ptr<FollowedPodcasts> m_followed;
    std::unique_ptr<PodcastAccountSync> m_sync;
};

void PodcastsTest::init()
{
    m_sync.reset();
    m_followed.reset();
    m_places.reset();
    m_rows.reset();
    m_library = std::make_unique<TempLibrary>();
    QVERIFY(m_library->ok());
    m_rows = std::make_unique<lmp::core::db::PodcastRepository>(m_library->database());
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_now = QDateTime(QDate(2026, 12, 20), QTime(12, 0), QTimeZone::UTC);
    m_account = QStringLiteral("owner-a");
    m_questions.clear();
    m_pagesRead.clear();
    m_pages.clear();

    const auto account = [this] { return m_account; };
    const auto now = [this] { return m_now = m_now.addSecs(1); };
    m_places = std::make_unique<EpisodePlaces>(
        EpisodePlaces::Dependencies{.repository = *m_rows, .gate = *m_gate, .account = account, .now = now});
    m_followed = std::make_unique<FollowedPodcasts>(
        FollowedPodcasts::Dependencies{.repository = *m_rows, .gate = *m_gate, .account = account, .now = now});
    m_sync = std::make_unique<PodcastAccountSync>(PodcastAccountSync::Dependencies{
        .followed = *m_followed,
        .places = *m_places,
        .isInUse = [this] { return !m_account.isEmpty(); },
        .library = [this] { return ask(QStringLiteral("library")); },
        .follow =
            [this](const QString& id, const QByteArray& body) { return ask(QStringLiteral("follow ") + id, body); },
        .unfollow = [this](const QString& id) { return ask(QStringLiteral("unfollow ") + id); },
        .savePlace =
            [this](const QString& id, const QByteArray& body) { return ask(QStringLiteral("place ") + id, body); },
    });
}

QFuture<PodcastAccountSync::Answer> PodcastsTest::ask(const QString& id, const QByteArray& body)
{
    Question& question = m_questions.emplace_back(Question{id, QJsonDocument::fromJson(body).object(), {}});
    question.promise.start();
    return question.promise.future();
}

void PodcastsTest::answer(PodcastAccountSync::Answer answer)
{
    QVERIFY(!m_questions.empty());
    m_questions.back().promise.addResult(std::move(answer));
    m_questions.back().promise.finish();
    QCoreApplication::processEvents();
}

void PodcastsTest::aPlaceSaysWhereToGoOn()
{
    const EpisodePlace started{.positionSeconds = 900.0, .durationSeconds = kHour};
    QVERIFY(podcasts::isStarted(started));
    QCOMPARE(podcasts::startSecondsOf(started), 897.0);
    QCOMPARE(podcasts::heardShare(started, 0.0), 0.25);
    QCOMPARE(podcasts::secondsLeft(started, 0.0), 2700.0);

    // What the place doesn't know, the episode may.
    QCOMPARE(podcasts::heardShare({.positionSeconds = 900.0}, 1800.0), 0.5);
    QCOMPARE(podcasts::heardShare({.positionSeconds = 900.0}, 0.0), 0.0);

    const EpisodePlace finished{.positionSeconds = kHour, .durationSeconds = kHour, .isFinished = true};
    QVERIFY(!podcasts::isStarted(finished));
    QCOMPARE(podcasts::startSecondsOf(finished), 0.0);
    QCOMPARE(podcasts::secondsLeft(finished, 0.0), kHour);
}

void PodcastsTest::aLookInsideIsNoStart()
{
    const Track episode = serviceEpisode("7-1a", QStringLiteral("One"));
    m_places->keep(episode, 14.0, kHour);
    QVERIFY(!m_places->placeOf(episode));
    m_places->keep(episode, 16.0, kHour);
    QCOMPARE(m_places->startOf(episode), 13.0);
    QCOMPARE(titlesOf(m_places->started()), QStringList{QStringLiteral("One")});
}

void PodcastsTest::aPlaceFollowsPlayback()
{
    const Track episode = serviceEpisode("7-1a", QStringLiteral("One"));
    QSignalSpy kept(m_places.get(), &EpisodePlaces::kept);
    m_places->follow(episode, 0.0, kHour);
    m_places->follow(episode, 10.0, kHour);
    QCOMPARE(kept.count(), 0);
    m_places->follow(episode, 15.0, kHour);
    QCOMPARE(kept.count(), 1);
    m_places->follow(episode, 16.0, kHour);
    QCOMPARE(kept.count(), 1);
    // A pause counts at once, unless nothing was heard since.
    m_places->keep(episode, 18.0, kHour);
    m_places->keep(episode, 18.0, kHour);
    QCOMPARE(kept.count(), 2);
    QCOMPARE(m_places->placeOf(episode)->positionSeconds, 18.0);

    // Playing it again goes on from there, which is not listening yet.
    m_places->follow(serviceEpisode("7-1b", QStringLiteral("Two")), 0.0, kHour);
    m_places->follow(episode, m_places->startOf(episode), kHour);
    QCOMPARE(kept.count(), 2);
}

void PodcastsTest::nearTheEndIsFinished()
{
    const Track episode = serviceEpisode("7-1a", QStringLiteral("One"));
    m_places->keep(episode, kHour - 46.0, kHour);
    QVERIFY(!m_places->placeOf(episode)->isFinished);
    m_places->keep(episode, kHour - 44.0, kHour);
    QVERIFY(m_places->placeOf(episode)->isFinished);
    QCOMPARE(m_places->startOf(episode), 0.0);
    QVERIFY(m_places->started().isEmpty());
}

void PodcastsTest::episodesCanBeMarked()
{
    const Track episode = serviceEpisode("7-1a", QStringLiteral("One"));
    m_places->mark(episode, true);
    QVERIFY(m_places->placeOf(episode)->isFinished);
    QCOMPARE(m_places->placeOf(episode)->durationSeconds, kHour);
    m_places->mark(episode, false);
    QVERIFY(!m_places->placeOf(episode)->isFinished);
    QVERIFY(!podcasts::isStarted(*m_places->placeOf(episode)));
}

void PodcastsTest::eachAccountHasItsOwn()
{
    const Track episode = serviceEpisode("7-1a", QStringLiteral("One"));
    m_places->keep(episode, 900.0, kHour);
    QVERIFY(m_followed->setFollowed(servicePodcast("7", QStringLiteral("Daily Talk")), true));

    m_account.clear();
    QVERIFY(m_places->all().isEmpty());
    QVERIFY(m_followed->podcasts().isEmpty());
    m_account = QStringLiteral("owner-a");
    QCOMPARE(m_places->all().size(), 1);
    QCOMPARE(m_followed->podcasts().size(), 1);
}

void PodcastsTest::signingOutForgetsTheAccounts()
{
    const Track episode = serviceEpisode("7-1a", QStringLiteral("One"));
    const CatalogItem podcast = servicePodcast("7", QStringLiteral("Daily Talk"));
    for (const QString& account : {QStringLiteral("owner-a"), QString()}) {
        m_account = account;
        m_places->keep(episode, 900.0 + account.size(), kHour);
        QVERIFY(m_followed->setFollowed(podcast, true));
    }
    lmp::core::db::AccountRepository accounts(m_library->database());
    QVERIFY(accounts.removeSignedOutAccountData(QStringLiteral("owner-a")).isOk());

    QCOMPARE(m_places->all().size(), 1);
    QCOMPARE(m_followed->podcasts().size(), 1);
    m_account = QStringLiteral("owner-a");
    QVERIFY(m_places->all().isEmpty());
    QVERIFY(m_followed->podcasts().isEmpty());
}

void PodcastsTest::deletingAllDataForgetsEverything()
{
    m_places->keep(serviceEpisode("7-1a", QStringLiteral("One")), 900.0, kHour);
    QVERIFY(m_followed->setFollowed(servicePodcast("7", QStringLiteral("Daily Talk")), true));
    QVERIFY(lmp::core::db::TrackRepository(m_library->database()).clearAllUserData().isOk());
    QVERIFY(m_places->all().isEmpty());
    QVERIFY(m_followed->podcasts().isEmpty());
}

void PodcastsTest::nothingChangesDuringACleanUp()
{
    QVERIFY(m_gate->closeAdmissions());
    m_places->keep(serviceEpisode("7-1a", QStringLiteral("One")), 900.0, kHour);
    QVERIFY(m_places->all().isEmpty());
    QVERIFY(!m_followed->setFollowed(servicePodcast("7", QStringLiteral("Daily Talk")), true));
}

void PodcastsTest::theLaterPlaceWins()
{
    const Track episode = serviceEpisode("7-1a", QStringLiteral("One"));
    m_places->keep(episode, 900.0, kHour);
    const QDateTime here = m_places->placeOf(episode)->updatedAt;
    Track unnamed = episode;
    unnamed.title.clear();

    m_places->takeIn({{unnamed, {.positionSeconds = 60.0, .updatedAt = here.addSecs(-5)}}});
    QCOMPARE(m_places->placeOf(episode)->positionSeconds, 900.0);
    m_places->takeIn({{unnamed, {.positionSeconds = 1200.0, .updatedAt = here.addSecs(5)}}});
    QCOMPARE(m_places->placeOf(episode)->positionSeconds, 1200.0);
    // The place alone came, so the details from here stay.
    QCOMPARE(titlesOf(m_places->started()), QStringList{QStringLiteral("One")});
}

void PodcastsTest::podcastsAreFollowed()
{
    const CatalogItem talk = servicePodcast("7", QStringLiteral("Daily Talk"));
    const CatalogItem news = servicePodcast("8", QStringLiteral("News"));
    QSignalSpy changes(m_followed.get(), &FollowedPodcasts::changed);
    QVERIFY(m_followed->setFollowed(talk, true));
    QVERIFY(m_followed->setFollowed(news, true));
    QVERIFY(!m_followed->setFollowed(news, true));
    QCOMPARE(changes.count(), 2);

    // What was read from the database opens the same page.
    QCOMPARE(m_followed->podcasts(), (QList<CatalogItem>{news, talk}));
    QVERIFY(m_followed->isFollowed(talk.sourceUrl));
    QVERIFY(m_followed->setFollowed(talk, false));
    QVERIFY(!m_followed->isFollowed(talk.sourceUrl));
}

std::unique_ptr<NewEpisodes> PodcastsTest::newEpisodes(bool sourceKnows)
{
    return std::make_unique<NewEpisodes>(NewEpisodes::Dependencies{
        .followed = *m_followed,
        .sourceKnows = [sourceKnows] { return sourceKnows; },
        .fromSource =
            [this] {
                m_pagesRead.append(QStringLiteral("all"));
                return QtFuture::makeReadyValueFuture(
                    NewEpisodes::Episodes(QList<Track>{serviceEpisode("7-1a", QStringLiteral("One"))}));
            },
        .page =
            [this](const lmp::core::account::LibraryArtistIdentity& podcast) {
                m_pagesRead.append(podcast.name);
                return QtFuture::makeReadyValueFuture(m_pages.value(
                    podcast.name, NewEpisodes::Page(Failure::of(FailureKind::Network, QStringLiteral("down")))));
            },
        .now = [this] { return m_now; }});
}

void PodcastsTest::newEpisodesComeFromThePages()
{
    const auto published = [](const char* id, const char* title, const char* day) {
        Track episode = serviceEpisode(id, QLatin1StringView(title));
        episode.dateAdded = QLatin1StringView(day);
        return episode;
    };
    lmp::core::catalog::Detail talk;
    talk.tracks = {published("7-1a", "Old", "2026-01-01"), published("7-1b", "Undated", ""),
                   published("7-1c", "First", "2026-12-01"), published("7-1d", "Third", "2026-12-18")};
    lmp::core::catalog::Detail news;
    news.tracks = {published("8-1a", "Second", "2026-12-10")};
    m_pages.insert(QStringLiteral("Talk"), talk);
    m_pages.insert(QStringLiteral("News"), news);

    const std::unique_ptr<NewEpisodes> latest = newEpisodes(false);
    QVERIFY(latest->latest().result().value().isEmpty());
    for (const char* name : {"Talk", "News", "Gone"}) {
        const QByteArray id = QByteArray::number(qHash(name));
        QVERIFY(m_followed->setFollowed(servicePodcast(id.constData(), QLatin1StringView(name)), true));
    }
    QFuture<NewEpisodes::Episodes> answer = latest->latest();
    QTRY_VERIFY(answer.isFinished());
    QCOMPARE(titlesOf(answer.result().value()),
             (QStringList{QStringLiteral("Third"), QStringLiteral("Second"), QStringLiteral("First")}));
    QCOMPARE(m_pagesRead.size(), 3);

    // Kept for a while, and read again once other podcasts are followed.
    (void)latest->latest();
    QCOMPARE(m_pagesRead.size(), 3);
    QVERIFY(m_followed->setFollowed(m_followed->podcasts().first(), false));
    answer = latest->latest();
    QTRY_VERIFY(answer.isFinished());
    QCOMPARE(m_pagesRead.size(), 5);
}

void PodcastsTest::newEpisodesAreAskedOfASourceThatKnows()
{
    QVERIFY(m_followed->setFollowed(servicePodcast("7", QStringLiteral("Talk")), true));
    const std::unique_ptr<NewEpisodes> latest = newEpisodes(true);
    QCOMPARE(titlesOf(latest->latest().result().value()), QStringList{QStringLiteral("One")});
    QCOMPARE(m_pagesRead, QStringList{QStringLiteral("all")});
    m_now = m_now.addDuration(NewEpisodes::FreshFor);
    (void)latest->latest();
    QCOMPARE(m_pagesRead.size(), 2);
}

void PodcastsTest::theAccountHearsOfChanges()
{
    const CatalogItem talk = servicePodcast("7", QStringLiteral("Daily Talk"));
    QVERIFY(m_followed->setFollowed(talk, true));
    QCOMPARE(m_questions.back().id, QStringLiteral("follow 7"));
    QCOMPARE(m_questions.back().body.value(QStringLiteral("show")).toObject().value(QStringLiteral("name")).toString(),
             QStringLiteral("Daily Talk"));
    answer(QByteArray("{}"));
    QVERIFY(m_followed->isFollowed(talk.sourceUrl));
    QVERIFY(m_followed->setFollowed(talk, false));
    QCOMPARE(m_questions.back().id, QStringLiteral("unfollow 7"));

    m_places->keep(serviceEpisode("7-1a", QStringLiteral("One")), 900.4, kHour);
    QCOMPARE(m_questions.back().id, QStringLiteral("place 7-1a"));
    const QJsonObject place = m_questions.back().body;
    QCOMPARE(place.value(QStringLiteral("positionSec")).toInt(), 900);
    QCOMPARE(place.value(QStringLiteral("finished")).toBool(), false);
    QVERIFY(place.value(QStringLiteral("at")).toString().endsWith(QLatin1Char('Z')));
    QCOMPARE(place.value(QStringLiteral("episode")).toObject().value(QStringLiteral("title")).toString(),
             QStringLiteral("One"));
}

void PodcastsTest::whatTheAccountRefusesIsTakenBack()
{
    const CatalogItem talk = servicePodcast("7", QStringLiteral("Daily Talk"));
    QSignalSpy failures(m_sync.get(), &PodcastAccountSync::followFailed);
    QVERIFY(m_followed->setFollowed(talk, true));
    answer(Failure::of(FailureKind::Network, QStringLiteral("down")));
    QVERIFY(!m_followed->isFollowed(talk.sourceUrl));
    QCOMPARE(failures.count(), 1);
    // Taking it back is nothing to send.
    QCOMPARE(m_questions.size(), 1U);
}

void PodcastsTest::theAccountsLibraryIsTakenIn()
{
    QVERIFY(m_followed->setFollowed(servicePodcast("9", QStringLiteral("Left elsewhere")), true));
    m_sync->refresh();
    QCOMPARE(m_questions.back().id, QStringLiteral("library"));
    answer(QByteArray(R"({"shows":[{"show":{"id":"7","name":"Daily Talk"},"followedAt":"2026-12-19T10:00:00.000Z"}],
        "places":[{"episodeId":"7-1a","positionSec":900,"durationSec":3600,"updatedAt":"2026-12-19T11:00:00.000Z"},
                  {"episodeId":"7-1b","positionSec":3600,"durationSec":3600,"finished":true,
                   "updatedAt":"2026-12-18T11:00:00.000Z"}],
        "unfinished":[{"id":"7-1a","title":"One","showName":"Daily Talk"}]})"));

    QCOMPARE(m_followed->podcasts().size(), 1);
    QCOMPARE(m_followed->podcasts().first().title, QStringLiteral("Daily Talk"));
    QCOMPARE(titlesOf(m_places->started()), QStringList{QStringLiteral("One")});
    QVERIFY(m_places->placeOf(serviceEpisode("7-1b", {}))->isFinished);

    // An answer that is no library changes nothing.
    m_sync->refresh();
    answer(QByteArray("nope"));
    QCOMPARE(m_followed->podcasts().size(), 1);
}

void PodcastsTest::anOlderLibraryDoesNotUndoAChange()
{
    m_sync->refresh();
    Question older = std::move(m_questions.back());
    QVERIFY(m_followed->setFollowed(servicePodcast("7", QStringLiteral("Daily Talk")), true));
    older.promise.addResult(QByteArray(R"({"shows":[]})"));
    older.promise.finish();
    QCoreApplication::processEvents();
    QCOMPARE(m_followed->podcasts().size(), 1);
}

void PodcastsTest::otherSourcesAreNotSent()
{
    using lmp::core::addon::AddonSongKind;
    m_places->keep(lmp::test::AddonsFixture::addonSong(QStringLiteral("a"), QStringLiteral("e"), AddonSongKind::Episode),
                   900.0, kHour);
    QCOMPARE(m_places->all().size(), 1);
    QVERIFY(m_questions.empty());

    m_account.clear();
    QVERIFY(m_followed->setFollowed(servicePodcast("7", QStringLiteral("Daily Talk")), true));
    m_sync->refresh();
    QVERIFY(m_questions.empty());
}

QTEST_GUILESS_MAIN(PodcastsTest)
#include "tst_podcasts.moc"
