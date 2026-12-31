#include <QLocale>
#include <QPromise>
#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <vector>

#include "../core/AddonsFixture.h"
#include "../core/PlayerFixture.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/PodcastRepository.h"
#include "core/db/TrackRepository.h"
#include "core/library/TrackActions.h"
#include "core/podcasts/EpisodePlaces.h"
#include "core/podcasts/FollowedPodcasts.h"
#include "core/podcasts/NewEpisodes.h"
#include "ui/broadcasts/EpisodeText.h"
#include "ui/broadcasts/PodcastMenu.h"
#include "ui/broadcasts/PodcastTopicViewModel.h"
#include "ui/broadcasts/PodcastViewModel.h"
#include "ui/broadcasts/PodcastsViewModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/toasts/ToastQueue.h"
#include "ui/tracks/TrackMenuBuilder.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::Track;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddonItemKind;
using lmp::core::addon::AddonSongKind;
using lmp::core::catalog::BroadcastSource;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::Detail;
using lmp::core::podcasts::EpisodePlaces;
using lmp::core::podcasts::FollowedPodcasts;
using lmp::core::podcasts::NewEpisodes;
using lmp::test::AddonsFixture;
using lmp::ui::CatalogCardModel;
using lmp::ui::CollectionCardModel;
using lmp::ui::EpisodeListModel;
using lmp::ui::EpisodeText;
using lmp::ui::MenuItemListModel;
using lmp::ui::PodcastEpisodes;
using lmp::ui::PodcastMenu;
using lmp::ui::PodcastsViewModel;
using lmp::ui::PodcastTopicViewModel;
using lmp::ui::PodcastViewModel;
using lmp::ui::Route;
using lmp::ui::TrackMenuBuilder;

namespace {

constexpr double kHour = 3600.0;

// Answers when the test says so, and counts what it is asked.
class ScriptedSource final : public BroadcastSource {
public:
    QFuture<PopularPodcasts> popularPodcasts(const QString& country, const QString& topic) override
    {
        asked.append(QStringLiteral("popular %1 %2").arg(country, topic).trimmed());
        return started(popular);
    }

    QFuture<Podcasts> podcastsNamed(const QString& name) override
    {
        asked.append(QStringLiteral("named ") + name);
        return started(named);
    }

    QFuture<Stations> popularStations(const QString&) override { return noStations(); }
    QFuture<Stations> stationsNamed(const QString&) override { return noStations(); }

    QStringList asked;
    QPromise<PopularPodcasts> popular;
    QPromise<Podcasts> named;

private:
    template <typename T>
    [[nodiscard]] static QFuture<T> started(QPromise<T>& promise)
    {
        promise = QPromise<T>();
        promise.start();
        return promise.future();
    }

    [[nodiscard]] static QFuture<Stations> noStations()
    {
        return QtFuture::makeReadyValueFuture(Stations(QList<Track>()));
    }
};

template <typename T>
void finish(QPromise<T>& promise, T answer)
{
    promise.addResult(std::move(answer));
    promise.finish();
    settle();
}

struct PageQuestion {
    QString podcast;
    PodcastEpisodes::Part part;
    QPromise<PodcastEpisodes::Answer> promise;
};

[[nodiscard]] QStringList titlesOf(const EpisodeListModel& episodes)
{
    QStringList titles;
    for (const Track& episode : episodes.episodes()) {
        titles.append(episode.title);
    }
    return titles;
}

[[nodiscard]] QStringList titlesOf(const CatalogCardModel& podcasts)
{
    QStringList titles;
    for (int row = 0; row < podcasts.count(); ++row) {
        titles.append(podcasts.itemAt(row)->title);
    }
    return titles;
}

[[nodiscard]] QVariant valueAt(const QAbstractItemModel& model, int row, int role)
{
    return model.data(model.index(row, 0), role);
}

[[nodiscard]] QStringList idsOf(const MenuItemListModel& menu)
{
    QStringList ids;
    for (const MenuItemListModel::Item& item : menu.items()) {
        ids.append(item.id);
    }
    return ids;
}

[[nodiscard]] QString labelOf(const MenuItemListModel& menu, const QString& id)
{
    for (const MenuItemListModel::Item& item : menu.items()) {
        if (item.id == id) {
            return item.label;
        }
    }
    return {};
}

} // namespace

// The Podcasts page, the page of a podcast and the menu of its card, over an
// addon whose answers the test writes.
class PodcastPagesTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }
    void init();
    void cleanup();

    void lengthsAreShort_data();
    void lengthsAreShort();
    void datesLeaveOutThisYear();
    void topicsAreNamed();

    void popularPodcastsFillWholeRows();
    void aTileForEachTopic();
    void theTopicsStayOnTheirOwnPage();
    void aTopicHasItsOwnPage();
    void anotherTopicsPodcastsLeaveAtOnce();
    void aTopicThatFailsCanBeTriedAgain();
    void oneLetterIsNotSearchedFor();
    void anOlderSearchIsDropped();
    void aFailureCanBeTriedAgain();
    void anotherSourcesPodcastsLeaveAtOnce();
    void startedEpisodesLead();
    void theLeadsStayWhereTheyAre();
    void aNarrowPageHasFewerLeads();
    void theBarGoesOnWithTheHeldLead();

    void aPodcastShowsItsEpisodes();
    void moreEpisodesFollow();
    void theOldestComeFromTheBack();
    void episodesThatFailCanBeTriedAgain();
    void anotherPodcastsAnswerIsDropped();
    void anEpisodeSaysHowMuchIsLeft();
    void playBeginsWithTheFirstUnheard();
    void playGoesOnWithTheStarted();
    void followingShowsOnThePage();
    void theMenuShowsTheDescription();

    void theCardsMenuFollows();
    void theCardsMenuPlays();
    void aCardThatCannotPlaySaysWhy();

private:
    [[nodiscard]] Track episode(int number, const QString& podcast = QStringLiteral("p1")) const;
    [[nodiscard]] QList<Track> episodes(int from, int to) const;
    [[nodiscard]] CatalogItem podcast(const QString& id, const QString& title) const;
    // One podcast by this title, and the topics "true-crime" and "knitting".
    [[nodiscard]] BroadcastSource::PopularPodcasts chartOf(const QString& title) const;
    // The page of the topic in this row of the Podcasts page.
    void openTopic(int row);
    void open(const QString& podcastId);
    // Answers the page asked for last.
    void answerPage(const QList<Track>& episodes, int total = 0, std::optional<int> nextOffset = std::nullopt);
    void failPage();
    [[nodiscard]] QString playing() const;

    std::unique_ptr<AddonsFixture> m_addons;
    std::unique_ptr<PlayerFixture> m_playback;
    std::unique_ptr<lmp::core::PlayerController> m_player;
    std::unique_ptr<lmp::core::db::TrackRepository> m_tracks;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::core::db::PodcastRepository> m_rows;
    std::unique_ptr<EpisodePlaces> m_places;
    std::unique_ptr<FollowedPodcasts> m_followed;
    std::unique_ptr<NewEpisodes> m_newEpisodes;
    std::unique_ptr<lmp::ui::ToastQueue> m_toasts;
    std::unique_ptr<lmp::ui::TrackMenuController> m_trackMenu;
    std::unique_ptr<lmp::ui::Navigator> m_navigator;
    ScriptedSource m_source;
    ScriptedSource m_otherSource;
    bool m_usesOther = false;
    QList<Track> m_latest;
    std::vector<PageQuestion> m_pages;
    std::unique_ptr<PodcastsViewModel> m_podcasts;
    std::unique_ptr<PodcastTopicViewModel> m_topic;
    std::unique_ptr<PodcastViewModel> m_podcast;
    std::unique_ptr<PodcastMenu> m_menu;
    QString m_addon;
};

void PodcastPagesTest::init()
{
    m_addons = std::make_unique<AddonsFixture>();
    m_addon = m_addons->add(QStringLiteral("talk.example.test"), AddonAbility::Podcasts);
    m_addons->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | AddonAbility::Podcasts);
    m_playback = std::make_unique<PlayerFixture>();
    m_player = m_playback->makeController();
    m_usesOther = false;
    m_latest.clear();
    m_pages.clear();
    m_source.asked.clear();
    m_otherSource.asked.clear();

    lmp::core::db::Database& database = m_addons->library.database();
    m_tracks = std::make_unique<lmp::core::db::TrackRepository>(database);
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_player, *m_tracks, *m_collections, *m_groups, m_addons->modes, *m_gate, nullptr, nullptr});
    m_rows = std::make_unique<lmp::core::db::PodcastRepository>(database);

    const auto account = [] { return QStringLiteral(""); };
    m_places = std::make_unique<EpisodePlaces>(
        EpisodePlaces::Dependencies{.repository = *m_rows, .gate = *m_gate, .account = account});
    m_followed = std::make_unique<FollowedPodcasts>(
        FollowedPodcasts::Dependencies{.repository = *m_rows, .gate = *m_gate, .account = account});
    m_newEpisodes = std::make_unique<NewEpisodes>(NewEpisodes::Dependencies{
        .followed = *m_followed,
        .sourceKnows = [] { return true; },
        .fromSource = [this] { return QtFuture::makeReadyValueFuture(NewEpisodes::Episodes(m_latest)); },
        .page = {}});

    m_toasts = std::make_unique<lmp::ui::ToastQueue>();
    m_trackMenu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_navigator = std::make_unique<lmp::ui::Navigator>();
    const auto read = [this](const lmp::core::account::LibraryArtistIdentity& podcast,
                             const PodcastEpisodes::Part& part) {
        PageQuestion& question = m_pages.emplace_back(PageQuestion{podcast.name, part, {}});
        question.promise.start();
        return question.promise.future();
    };
    m_podcasts = std::make_unique<PodcastsViewModel>(PodcastsViewModel::Parts{
        .broadcasts = [this]() -> BroadcastSource& { return m_usesOther ? m_otherSource : m_source; },
        .places = *m_places,
        .followed = *m_followed,
        .newEpisodes = *m_newEpisodes,
        .actions = *m_actions,
        .player = *m_player,
        .trackMenu = *m_trackMenu,
        .navigator = *m_navigator,
        .country = [] { return QStringLiteral("in"); }});
    m_topic = std::make_unique<PodcastTopicViewModel>(PodcastTopicViewModel::Parts{
        .broadcasts = [this]() -> BroadcastSource& { return m_usesOther ? m_otherSource : m_source; },
        .navigator = *m_navigator,
        .country = [] { return QStringLiteral("in"); }});
    m_podcast = std::make_unique<PodcastViewModel>(PodcastViewModel::Parts{.read = read,
                                                                           .places = *m_places,
                                                                           .followed = *m_followed,
                                                                           .actions = *m_actions,
                                                                           .player = *m_player,
                                                                           .trackMenu = *m_trackMenu,
                                                                           .navigator = *m_navigator,
                                                                           .download = {}});
    m_menu = std::make_unique<PodcastMenu>(PodcastMenu::Parts{.read = read,
                                                              .places = *m_places,
                                                              .followed = *m_followed,
                                                              .actions = *m_actions,
                                                              .player = *m_player,
                                                              .toasts = *m_toasts});
}

void PodcastPagesTest::cleanup()
{
    m_menu.reset();
    m_podcast.reset();
    m_topic.reset();
    m_podcasts.reset();
    m_navigator.reset();
    m_trackMenu.reset();
    m_toasts.reset();
    m_newEpisodes.reset();
    m_followed.reset();
    m_places.reset();
    m_rows.reset();
    m_actions.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_tracks.reset();
    m_player.reset();
    m_playback.reset();
    m_addons.reset();
}

Track PodcastPagesTest::episode(int number, const QString& podcast) const
{
    Track episode = AddonsFixture::addonSong(m_addon, QStringLiteral("%1-e%2").arg(podcast).arg(number),
                                             AddonSongKind::Episode);
    episode.title = QStringLiteral("Episode %1").arg(number);
    episode.artist = QStringLiteral("Show ") + podcast;
    episode.album = episode.artist;
    episode.albumCatalogId = podcast;
    episode.durationSeconds = kHour;
    return episode;
}

// Counted down, as the newest has the highest number.
QList<Track> PodcastPagesTest::episodes(int from, int to) const
{
    QList<Track> list;
    for (int number = from; number >= to; --number) {
        list.append(episode(number));
    }
    return list;
}

CatalogItem PodcastPagesTest::podcast(const QString& id, const QString& title) const
{
    CatalogItem podcast;
    podcast.type = lmp::core::catalog::ResourceType::Playlist;
    podcast.title = title;
    podcast.collectionTarget = lmp::core::addon::addonPageIdentity({m_addon, AddonItemKind::Podcast, id}, title);
    podcast.sourceUrl = podcast.collectionTarget->sourceUrl;
    return podcast;
}

BroadcastSource::PopularPodcasts PodcastPagesTest::chartOf(const QString& title) const
{
    return BroadcastSource::PopularPodcasts(lmp::core::catalog::PodcastChart{
        .topics = {{QStringLiteral("true-crime"), QStringLiteral("Crime")},
                   {QStringLiteral("knitting"), QStringLiteral("Knitting")}},
        .podcasts = {podcast(QStringLiteral("p1"), title)}});
}

void PodcastPagesTest::openTopic(int row)
{
    m_navigator->push(Route(Route::Kind::Podcasts));
    finish(m_source.popular, chartOf(QStringLiteral("One")));
    m_podcasts->openTopic(row);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::PodcastTopic);
}

void PodcastPagesTest::open(const QString& podcastId)
{
    m_podcast->openPodcastOf(episode(1, podcastId));
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Podcast);
}

void PodcastPagesTest::answerPage(const QList<Track>& episodes, int total, std::optional<int> nextOffset)
{
    QVERIFY(!m_pages.empty());
    Detail detail;
    detail.item = podcast(QStringLiteral("p1"), QStringLiteral("Daily Talk"));
    detail.item.trackCount = total;
    detail.item.genreNames = {QStringLiteral("true-crime")};
    detail.tracks = episodes;
    detail.nextOffset = nextOffset;
    finish(m_pages.back().promise, PodcastEpisodes::Answer(detail));
}

void PodcastPagesTest::failPage()
{
    QVERIFY(!m_pages.empty());
    finish(m_pages.back().promise,
           PodcastEpisodes::Answer(Failure::of(FailureKind::Network, QStringLiteral("unreachable"))));
}

QString PodcastPagesTest::playing() const
{
    const std::optional<Track>& current = m_player->currentTrack();
    return current && m_player->playingOrStarting() ? current->title : QString();
}

// ---- What is written --------------------------------------------------------

void PodcastPagesTest::lengthsAreShort_data()
{
    QTest::addColumn<double>("seconds");
    QTest::addColumn<QString>("length");
    QTest::addColumn<QString>("left");

    QTest::newRow("unknown") << 0.0 << QString() << QString();
    QTest::newRow("seconds") << 12.0 << QStringLiteral("1 min") << QStringLiteral("1 min left");
    QTest::newRow("minutes") << 2520.0 << QStringLiteral("42 min") << QStringLiteral("42 min left");
    QTest::newRow("almost an hour") << 3590.0 << QStringLiteral("1 hr") << QStringLiteral("1 hr left");
    QTest::newRow("hours") << 4200.0 << QStringLiteral("1 hr 10 min") << QStringLiteral("1 hr 10 min left");
}

void PodcastPagesTest::lengthsAreShort()
{
    QFETCH(double, seconds);
    QTEST(EpisodeText::length(seconds), "length");
    QTEST(EpisodeText::left(seconds), "left");
}

void PodcastPagesTest::datesLeaveOutThisYear()
{
    const QDate today(2026, 12, 28);
    QCOMPARE(EpisodeText::date(QStringLiteral("2026-12-03"), today), QStringLiteral("3 Dec"));
    QCOMPARE(EpisodeText::date(QStringLiteral("2025-12-03"), today), QStringLiteral("3 Dec 2025"));
    QCOMPARE(EpisodeText::date(QStringLiteral("soon"), today), QString());
}

void PodcastPagesTest::topicsAreNamed()
{
    QCOMPARE(EpisodeText::topic(QStringLiteral("film-and-tv")), QStringLiteral("Film and TV"));
    QCOMPARE(EpisodeText::topic(QStringLiteral("Film and TV")), QStringLiteral("Film and TV"));
    QCOMPARE(EpisodeText::topic(QStringLiteral("Knitting")), QStringLiteral("Knitting"));
}

// ---- The Podcasts page ------------------------------------------------------

void PodcastPagesTest::popularPodcastsFillWholeRows()
{
    m_podcasts->setColumns(2);
    m_navigator->push(Route(Route::Kind::Podcasts));
    QCOMPARE(m_source.asked, QStringList{QStringLiteral("popular in")});
    QVERIFY(m_podcasts->loading());
    finish(m_source.popular, BroadcastSource::PopularPodcasts(lmp::core::catalog::PodcastChart{
                                 .podcasts = {podcast(QStringLiteral("p1"), QStringLiteral("One")),
                                              podcast(QStringLiteral("p2"), QStringLiteral("Two")),
                                              podcast(QStringLiteral("p3"), QStringLiteral("Three"))}}));
    QVERIFY(!m_podcasts->loading());
    QCOMPARE(m_podcasts->topics()->count(), 0);
    QCOMPARE(titlesOf(*m_podcasts->found()), QStringList({QStringLiteral("One"), QStringLiteral("Two")}));

    // A window of another width.
    m_podcasts->setColumns(3);
    QCOMPARE(m_podcasts->found()->count(), 3);

    m_podcasts->openPodcast(m_podcasts->found(), 2);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Podcast);
    QCOMPARE(m_podcast->title(), QStringLiteral("Three"));
}

void PodcastPagesTest::aTileForEachTopic()
{
    m_navigator->push(Route(Route::Kind::Podcasts));
    finish(m_source.popular, chartOf(QStringLiteral("One")));
    const CollectionCardModel& topics = *m_podcasts->topics();
    QCOMPARE(topics.count(), 2);
    // A known one goes by the name it has here, any other by its own.
    QCOMPARE(topics.cardAt(0).title, QStringLiteral("True crime"));
    QCOMPARE(topics.cardAt(0).tileObject, QStringLiteral("magnifier"));
    QCOMPARE(topics.cardAt(1).title, QStringLiteral("Knitting"));
    QCOMPARE(topics.cardAt(1).tileObject, QStringLiteral("any-name"));

    // The next source has one list only.
    m_usesOther = true;
    m_podcasts->refresh();
    QCOMPARE(topics.count(), 0);
}

void PodcastPagesTest::theTopicsStayOnTheirOwnPage()
{
    m_navigator->push(Route(Route::Kind::Podcasts));
    finish(m_source.popular, chartOf(QStringLiteral("One")));
    m_podcasts->openTopics();
    QCOMPARE(m_navigator->current().kind(), Route::Kind::PodcastTopics);
    QCOMPARE(m_podcasts->topics()->count(), 2);

    m_podcasts->openTopic(1);
    QCOMPARE(m_navigator->current().param(QStringLiteral("id")), QStringLiteral("knitting"));
    // There is no such row.
    m_podcasts->openTopic(2);
    QCOMPARE(m_topic->title(), QStringLiteral("Knitting"));
}

void PodcastPagesTest::aTopicHasItsOwnPage()
{
    openTopic(0);
    QCOMPARE(m_source.asked.last(), QStringLiteral("popular in true-crime"));
    QCOMPARE(m_topic->title(), QStringLiteral("True crime"));
    QCOMPARE(m_topic->tileObject(), QStringLiteral("magnifier"));
    QVERIFY(m_topic->tileColor().isValid());
    QVERIFY(m_topic->loading());

    QSignalSpy arrivals(m_topic.get(), &PodcastTopicViewModel::arrived);
    finish(m_source.popular, chartOf(QStringLiteral("Cold Cases")));
    QVERIFY(!m_topic->loading());
    QVERIFY(m_topic->error().isEmpty());
    QCOMPARE(titlesOf(*m_topic->podcasts()), QStringList{QStringLiteral("Cold Cases")});
    QCOMPARE(arrivals.count(), 1);
    // The Podcasts page keeps its own.
    QCOMPARE(titlesOf(*m_podcasts->found()), QStringList{QStringLiteral("One")});

    // Back from one of its podcasts, they are still there while it asks again.
    m_podcasts->openPodcast(m_topic->podcasts(), 0);
    QCOMPARE(m_podcast->title(), QStringLiteral("Cold Cases"));
    m_navigator->back();
    QCOMPARE(m_topic->podcasts()->count(), 1);
    finish(m_source.popular, chartOf(QStringLiteral("Cold Cases")));
    QCOMPARE(arrivals.count(), 1);
}

void PodcastPagesTest::anotherTopicsPodcastsLeaveAtOnce()
{
    openTopic(0);
    QPromise<BroadcastSource::PopularPodcasts> older = std::move(m_source.popular);
    m_navigator->back();
    m_podcasts->openTopic(1);
    finish(older, chartOf(QStringLiteral("Cold Cases")));
    QCOMPARE(m_topic->podcasts()->count(), 0);
    QVERIFY(m_topic->loading());

    finish(m_source.popular, chartOf(QStringLiteral("Purl")));
    QCOMPARE(titlesOf(*m_topic->podcasts()), QStringList{QStringLiteral("Purl")});
    m_usesOther = true;
    m_topic->refresh();
    QCOMPARE(m_topic->podcasts()->count(), 0);
}

void PodcastPagesTest::aTopicThatFailsCanBeTriedAgain()
{
    openTopic(0);
    finish(m_source.popular,
           BroadcastSource::PopularPodcasts(Failure::of(FailureKind::Network, QStringLiteral("unreachable"))));
    QVERIFY(!m_topic->error().isEmpty());
    QVERIFY(m_topic->canRetry());

    m_topic->refresh();
    QVERIFY(m_topic->loading());
    QVERIFY(m_topic->error().isEmpty());
    finish(m_source.popular, BroadcastSource::PopularPodcasts(lmp::core::catalog::PodcastChart{}));
    QVERIFY(!m_topic->error().isEmpty());
    QVERIFY(!m_topic->canRetry());
}

void PodcastPagesTest::oneLetterIsNotSearchedFor()
{
    m_navigator->push(Route(Route::Kind::Podcasts));
    m_podcasts->find(QStringLiteral("d"));
    QCOMPARE(m_podcasts->name(), QStringLiteral("d"));
    QVERIFY(!m_podcasts->searching());
    QCOMPARE(m_source.asked.size(), 1);

    m_podcasts->find(QStringLiteral("da"));
    QVERIFY(m_podcasts->searching());
    QCOMPARE(m_source.asked.last(), QStringLiteral("named da"));

    // What is left of a name is still what the listener typed.
    m_podcasts->find(QStringLiteral("d"));
    QCOMPARE(m_podcasts->name(), QStringLiteral("d"));
    QVERIFY(!m_podcasts->searching());
    QCOMPARE(m_source.asked.last(), QStringLiteral("popular in"));
}

void PodcastPagesTest::anOlderSearchIsDropped()
{
    m_navigator->push(Route(Route::Kind::Podcasts));
    m_podcasts->find(QStringLiteral("daily"));
    QPromise<BroadcastSource::Podcasts> older = std::move(m_source.named);
    m_podcasts->find(QStringLiteral("daily talk"));
    finish(older, BroadcastSource::Podcasts(QList{podcast(QStringLiteral("p1"), QStringLiteral("Older"))}));
    QCOMPARE(m_podcasts->found()->count(), 0);
    QVERIFY(m_podcasts->loading());

    finish(m_source.named, BroadcastSource::Podcasts(QList<CatalogItem>()));
    QVERIFY(m_podcasts->error().contains(QStringLiteral("daily talk")));
    QVERIFY(!m_podcasts->canRetry());
}

void PodcastPagesTest::aFailureCanBeTriedAgain()
{
    m_navigator->push(Route(Route::Kind::Podcasts));
    finish(m_source.popular,
           BroadcastSource::PopularPodcasts(Failure::of(FailureKind::Network, QStringLiteral("unreachable"))));
    QVERIFY(!m_podcasts->error().isEmpty());
    QVERIFY(m_podcasts->canRetry());

    m_podcasts->refresh();
    QVERIFY(m_podcasts->error().isEmpty());
    finish(m_source.popular,
           BroadcastSource::PopularPodcasts(Failure::of(FailureKind::Forbidden, QStringLiteral("not in the plan"))));
    QVERIFY(!m_podcasts->canRetry());
}

void PodcastPagesTest::anotherSourcesPodcastsLeaveAtOnce()
{
    const auto one = [this] {
        return BroadcastSource::PopularPodcasts(
            lmp::core::catalog::PodcastChart{.podcasts = {podcast(QStringLiteral("p1"), QStringLiteral("One"))}});
    };
    m_navigator->push(Route(Route::Kind::Podcasts));
    finish(m_source.popular, one());
    // The same source again: what it held stays while it is asked.
    m_podcasts->refresh();
    QCOMPARE(m_podcasts->found()->count(), 1);

    m_usesOther = true;
    m_podcasts->refresh();
    QCOMPARE(m_podcasts->found()->count(), 0);
    QVERIFY(m_podcasts->loading());
}

void PodcastPagesTest::startedEpisodesLead()
{
    m_places->keep(episode(1, QStringLiteral("p2")), 900.0, kHour);
    m_places->mark(episode(9), true);
    m_followed->setFollowed(podcast(QStringLiteral("p1"), QStringLiteral("One")), true);
    m_latest = episodes(10, 1);
    m_navigator->push(Route(Route::Kind::Podcasts));
    settle();

    const EpisodeListModel& leads = *m_podcasts->leads();
    QCOMPARE(leads.count(), 4);
    QVERIFY(m_podcasts->leadStarted());
    QVERIFY(!m_podcasts->leadsStarted());
    QCOMPARE(leads.episodeAt(0).artist, QStringLiteral("Show p2"));
    QVERIFY(valueAt(leads, 0, EpisodeListModel::StartedRole).toBool());
    // The newest follow, without the one that was heard.
    QCOMPARE(titlesOf(leads).mid(1),
             QStringList({QStringLiteral("Episode 10"), QStringLiteral("Episode 8"), QStringLiteral("Episode 7")}));
    QCOMPARE(titlesOf(*m_podcasts->latest()),
             QStringList({QStringLiteral("Episode 6"), QStringLiteral("Episode 5"), QStringLiteral("Episode 4"),
                          QStringLiteral("Episode 3"), QStringLiteral("Episode 2"), QStringLiteral("Episode 1")}));
    QVERIFY(!m_podcasts->hasMoreLatest());
    QCOMPARE(m_podcasts->allLatest()->count(), 10);
}

void PodcastPagesTest::theLeadsStayWhereTheyAre()
{
    m_followed->setFollowed(podcast(QStringLiteral("p1"), QStringLiteral("One")), true);
    m_latest = episodes(4, 1);
    m_navigator->push(Route(Route::Kind::Podcasts));
    settle();
    const QStringList before = titlesOf(*m_podcasts->leads());
    QCOMPARE(before.size(), 4);

    m_podcasts->toggleEpisode(m_podcasts->leads(), 1);
    settle();
    QCOMPARE(playing(), before.at(1));
    m_places->keep(m_podcasts->leads()->episodeAt(1), 900.0, kHour);
    QCOMPARE(titlesOf(*m_podcasts->leads()), before);
    QVERIFY(valueAt(*m_podcasts->leads(), 1, EpisodeListModel::PlayingRole).toBool());

    m_podcasts->toggleEpisode(m_podcasts->leads(), 1);
    settle();
    QCOMPARE(playing(), QString());
    QVERIFY(valueAt(*m_podcasts->leads(), 1, EpisodeListModel::CurrentRole).toBool());
}

void PodcastPagesTest::aNarrowPageHasFewerLeads()
{
    m_followed->setFollowed(podcast(QStringLiteral("p1"), QStringLiteral("One")), true);
    m_latest = episodes(5, 1);
    m_navigator->push(Route(Route::Kind::Podcasts));
    settle();
    QCOMPARE(m_podcasts->latest()->count(), 1);

    m_podcasts->setLeadColumns(3);
    QCOMPARE(m_podcasts->leads()->count(), 3);
    // The one that left is among the new ones instead.
    QCOMPARE(titlesOf(*m_podcasts->latest()), QStringList({QStringLiteral("Episode 2"), QStringLiteral("Episode 1")}));

    m_podcasts->setLeadColumns(4);
    QCOMPARE(m_podcasts->leads()->count(), 4);
}

void PodcastPagesTest::theBarGoesOnWithTheHeldLead()
{
    m_followed->setFollowed(podcast(QStringLiteral("p1"), QStringLiteral("One")), true);
    m_latest = episodes(4, 1);
    m_navigator->push(Route(Route::Kind::Podcasts));
    settle();
    QVERIFY(!m_podcasts->leadStarted());

    m_podcasts->toggleLead();
    settle();
    QCOMPARE(playing(), QStringLiteral("Episode 4"));
    QVERIFY(m_podcasts->leadPlaying());

    m_podcasts->toggleEpisode(m_podcasts->leads(), 2);
    settle();
    QCOMPARE(playing(), QStringLiteral("Episode 2"));
    m_podcasts->toggleLead();
    settle();
    QCOMPARE(playing(), QString());
    QVERIFY(!m_podcasts->leadPlaying());

    m_podcasts->toggleLead();
    settle();
    QCOMPARE(playing(), QStringLiteral("Episode 2"));
}

// ---- The page of a podcast --------------------------------------------------

void PodcastPagesTest::aPodcastShowsItsEpisodes()
{
    open(QStringLiteral("p1"));
    // Its name is known from the episode it was opened by.
    QCOMPARE(m_podcast->title(), QStringLiteral("Show p1"));
    QVERIFY(m_podcast->loading());
    QVERIFY(m_podcast->info().isEmpty());

    answerPage(episodes(3, 1));
    QVERIFY(!m_podcast->loading());
    QCOMPARE(m_podcast->title(), QStringLiteral("Daily Talk"));
    QVERIFY(m_podcast->info().endsWith(QStringLiteral(" · True crime")));
    QCOMPARE(titlesOf(*m_podcast->episodes()),
             QStringList({QStringLiteral("Episode 3"), QStringLiteral("Episode 2"), QStringLiteral("Episode 1")}));

    // All of them are here.
    m_podcast->loadMore();
    QCOMPARE(m_pages.size(), 1U);
}

void PodcastPagesTest::moreEpisodesFollow()
{
    open(QStringLiteral("p1"));
    QCOMPARE(m_pages.back().part, (PodcastEpisodes::Part{.offset = 0, .limit = 50}));
    answerPage(episodes(120, 71), 120, 50);
    m_podcast->loadMore();
    QVERIFY(m_podcast->loadingMore());
    // Asked once, however often the page nears its end.
    m_podcast->loadMore();
    QCOMPARE(m_pages.size(), 2U);
    QCOMPARE(m_pages.back().part, (PodcastEpisodes::Part{.offset = 50, .limit = 50}));

    // One came out meanwhile and moved the others on.
    answerPage(episodes(71, 22), 121, 100);
    QCOMPARE(m_podcast->episodes()->count(), 99);
    QCOMPARE(titlesOf(*m_podcast->episodes()).last(), QStringLiteral("Episode 22"));
}

void PodcastPagesTest::theOldestComeFromTheBack()
{
    open(QStringLiteral("p1"));
    answerPage(episodes(120, 71), 120, 50);
    QVERIFY(m_podcast->canTurn());
    m_podcast->turnOrder();
    QVERIFY(m_podcast->oldestFirst());
    QCOMPARE(m_pages.back().part, (PodcastEpisodes::Part{.offset = 70, .limit = 50}));
    answerPage(episodes(50, 1), 120, std::nullopt);
    QCOMPARE(titlesOf(*m_podcast->episodes()).first(), QStringLiteral("Episode 1"));

    m_podcast->loadMore();
    QCOMPARE(m_pages.back().part, (PodcastEpisodes::Part{.offset = 20, .limit = 50}));
    answerPage(episodes(100, 51), 120, 70);
    m_podcast->loadMore();
    QCOMPARE(m_pages.back().part, (PodcastEpisodes::Part{.offset = 0, .limit = 20}));
    answerPage(episodes(120, 101), 120, 20);
    QCOMPARE(m_podcast->episodes()->count(), 120);

    // Nothing to ask for: all of them turn around.
    const std::size_t asked = m_pages.size();
    m_podcast->turnOrder();
    QCOMPARE(m_pages.size(), asked);
    QCOMPARE(titlesOf(*m_podcast->episodes()).first(), QStringLiteral("Episode 120"));
}

void PodcastPagesTest::episodesThatFailCanBeTriedAgain()
{
    open(QStringLiteral("p1"));
    failPage();
    QVERIFY(!m_podcast->error().isEmpty());
    m_podcast->retry();
    QVERIFY(m_podcast->error().isEmpty());
    answerPage(episodes(120, 71), 120, 50);

    m_podcast->loadMore();
    failPage();
    QVERIFY(m_podcast->error().isEmpty());
    QVERIFY(m_podcast->moreFailed());
    // Not by itself again: the end of the list would ask without a pause.
    const std::size_t asked = m_pages.size();
    m_podcast->loadMore();
    QCOMPARE(m_pages.size(), asked);
    m_podcast->retry();
    QCOMPARE(m_pages.size(), asked + 1);
    QVERIFY(!m_podcast->moreFailed());
}

void PodcastPagesTest::anotherPodcastsAnswerIsDropped()
{
    open(QStringLiteral("p1"));
    open(QStringLiteral("p2"));
    QCOMPARE(m_pages.size(), 2U);
    finish(m_pages.front().promise, PodcastEpisodes::Answer(Detail{.tracks = episodes(3, 1)}));
    QCOMPARE(m_podcast->episodes()->count(), 0);
    QCOMPARE(m_podcast->title(), QStringLiteral("Show p2"));
    QVERIFY(m_podcast->loading());
}

void PodcastPagesTest::anEpisodeSaysHowMuchIsLeft()
{
    open(QStringLiteral("p1"));
    QList<Track> three = episodes(3, 1);
    three.first().notes = QStringLiteral("One line.\n\n  Another.");
    answerPage(three);
    const EpisodeListModel& list = *m_podcast->episodes();
    QCOMPARE(valueAt(list, 0, EpisodeListModel::NotesLineRole).toString(), QStringLiteral("One line. Another."));
    QCOMPARE(valueAt(list, 0, EpisodeListModel::TimeTextRole).toString(), QStringLiteral("1 hr"));

    m_places->keep(episode(3), 1800.0, kHour);
    QCOMPARE(valueAt(list, 0, EpisodeListModel::TimeTextRole).toString(), QStringLiteral("30 min left"));
    QCOMPARE(valueAt(list, 0, EpisodeListModel::ProgressRole).toDouble(), 0.5);

    m_places->mark(episode(3), true);
    QCOMPARE(valueAt(list, 0, EpisodeListModel::TimeTextRole).toString(), QStringLiteral("Played"));
    QVERIFY(valueAt(list, 0, EpisodeListModel::PlayedRole).toBool());
    QVERIFY(!valueAt(list, 0, EpisodeListModel::StartedRole).toBool());
}

void PodcastPagesTest::playBeginsWithTheFirstUnheard()
{
    m_places->mark(episode(3), true);
    open(QStringLiteral("p1"));
    answerPage(episodes(3, 1));
    QVERIFY(!m_podcast->goesOn());
    m_podcast->toggle();
    settle();
    QCOMPARE(playing(), QStringLiteral("Episode 2"));
    QVERIFY(m_podcast->playing());

    m_podcast->toggle();
    settle();
    QVERIFY(!m_podcast->playing());
    // Paused in the middle of one.
    QVERIFY(m_podcast->goesOn());
}

void PodcastPagesTest::playGoesOnWithTheStarted()
{
    // An older one than the page has read, and one of another podcast.
    m_places->keep(episode(5), 900.0, kHour);
    m_places->keep(episode(1, QStringLiteral("p2")), 900.0, kHour);
    open(QStringLiteral("p1"));
    answerPage(episodes(120, 71), 120, 50);
    QVERIFY(m_podcast->goesOn());
    m_podcast->toggle();
    settle();
    QCOMPARE(playing(), QStringLiteral("Episode 5"));
    QCOMPARE(m_player->currentTrack()->artist, QStringLiteral("Show p1"));
}

void PodcastPagesTest::followingShowsOnThePage()
{
    open(QStringLiteral("p1"));
    answerPage(episodes(3, 1));
    QSignalSpy changed(m_podcast.get(), &PodcastViewModel::changed);
    m_podcast->toggleFollowed();
    QVERIFY(m_podcast->followed());
    QVERIFY(!changed.isEmpty());
    // Under the name its source gives it.
    QCOMPARE(m_followed->podcasts().first().title, QStringLiteral("Daily Talk"));
    m_podcast->toggleFollowed();
    QVERIFY(!m_podcast->followed());
}

void PodcastPagesTest::theMenuShowsTheDescription()
{
    open(QStringLiteral("p1"));
    QList<Track> two = episodes(2, 1);
    two.first().notes = QStringLiteral("What it is about.");
    answerPage(two);
    const QString description(TrackMenuBuilder::Description);

    m_podcast->prepareEpisodeMenu(0, false);
    QCOMPARE(labelOf(*m_trackMenu->menu(), description), QStringLiteral("Show description"));
    // It is the page of the podcast already.
    QVERIFY(!idsOf(*m_trackMenu->menu()).contains(QString(TrackMenuBuilder::Album)));
    QSignalSpy toggled(m_trackMenu.get(), &lmp::ui::TrackMenuController::descriptionToggled);
    m_trackMenu->trigger(description);
    QCOMPARE(toggled.size(), 1);

    m_podcast->prepareEpisodeMenu(0, true);
    QCOMPARE(labelOf(*m_trackMenu->menu(), description), QStringLiteral("Hide description"));
    // One without a description.
    m_podcast->prepareEpisodeMenu(1, false);
    QVERIFY(!idsOf(*m_trackMenu->menu()).contains(description));
}

// ---- The menu of a podcast's card -------------------------------------------

void PodcastPagesTest::theCardsMenuFollows()
{
    CatalogCardModel cards;
    cards.setItems({podcast(QStringLiteral("p1"), QStringLiteral("One"))});
    QVERIFY(!m_menu->prepare(&cards, 1));
    QVERIFY(m_menu->prepare(&cards, 0));
    QCOMPARE(idsOf(*m_menu->menu()), QStringList({QStringLiteral("play"), QStringLiteral("follow")}));
    QCOMPARE(labelOf(*m_menu->menu(), QStringLiteral("follow")), QStringLiteral("Follow"));
    m_menu->trigger(QStringLiteral("follow"));
    QCOMPARE(m_followed->podcasts().size(), 1);

    QVERIFY(m_menu->prepare(&cards, 0));
    QCOMPARE(labelOf(*m_menu->menu(), QStringLiteral("follow")), QStringLiteral("Unfollow"));
    m_menu->trigger(QStringLiteral("follow"));
    QVERIFY(m_followed->podcasts().isEmpty());
}

void PodcastPagesTest::theCardsMenuPlays()
{
    CatalogCardModel cards;
    cards.setItems({podcast(QStringLiteral("p1"), QStringLiteral("One"))});
    QVERIFY(m_menu->prepare(&cards, 0));
    m_menu->trigger(QStringLiteral("play"));
    QCOMPARE(m_pages.size(), 1U);
    answerPage(episodes(3, 1));
    QCOMPARE(playing(), QStringLiteral("Episode 3"));

    // It plays already: nothing is asked and nothing starts over.
    m_menu->trigger(QStringLiteral("play"));
    QCOMPARE(m_pages.size(), 1U);
    QCOMPARE(playing(), QStringLiteral("Episode 3"));
}

void PodcastPagesTest::aCardThatCannotPlaySaysWhy()
{
    CatalogCardModel cards;
    cards.setItems({podcast(QStringLiteral("p1"), QStringLiteral("One"))});
    QVERIFY(m_menu->prepare(&cards, 0));
    m_menu->trigger(QStringLiteral("play"));
    failPage();
    QCOMPARE(m_toasts->rowCount(), 1);
    QCOMPARE(playing(), QString());
}

QTEST_GUILESS_MAIN(PodcastPagesTest)
#include "tst_podcast_pages.moc"
