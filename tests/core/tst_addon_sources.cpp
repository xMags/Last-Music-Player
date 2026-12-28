#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "AddonsFixture.h"
#include "core/addon/AddonBroadcasts.h"
#include "core/addon/AddonImport.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/addon/AddonLyricsFinder.h"
#include "core/addon/AddonManifests.h"
#include "core/addon/AddonPages.h"
#include "core/addon/AddonRadio.h"
#include "core/addon/AddonSearch.h"
#include "core/catalog/OnlineSearch.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::Track;
using lmp::core::addon::AddonAbilities;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddonBroadcasts;
using lmp::core::addon::AddonItemKind;
using lmp::core::addon::AddonLyricsFinder;
using lmp::core::addon::AddonManifests;
using lmp::core::addon::AddonPages;
using lmp::core::addon::AddonRadio;
using lmp::core::addon::AddonSearch;
using lmp::core::addon::AddonSongKind;
using lmp::core::catalog::OnlineResults;
using lmp::core::catalog::Progress;
using lmp::core::lyrics::LyricsQuery;
using lmp::core::lyrics::LyricsResult;
using lmp::test::AddonsFixture;
using lmp::test::FakeHttpTransport;

namespace {

const QString kManifest = QStringLiteral("/manifest");
const QString kSearch = QStringLiteral("/v1/search");
const QString kRadio = QStringLiteral("/v1/radio");
const QString kLyrics = QStringLiteral("/v1/lyrics");
const QString kStations = QStringLiteral("/v1/stations");
const QString kFirst = QStringLiteral("one.example.test");
const QString kSecond = QStringLiteral("two.example.test");
const AddonAbilities kPages = AddonAbility::Search | AddonAbility::Pages;

FakeHttpTransport::Outcome found(const QByteArray& title)
{
    return FakeHttpTransport::ok(R"({"songs":[)" + AddonsFixture::songJson("s1", title) + "]}");
}

FakeHttpTransport::Outcome unreachable()
{
    return FakeHttpTransport::failed(FailureKind::Network);
}

// Stands for Melometa: answers when the test says so.
class FakeSearch final : public lmp::core::catalog::OnlineSearch {
public:
    void start(const QString& query, OnResults results) override
    {
        queries.append(query);
        onResults = std::move(results);
    }
    void cancel() override { onResults = {}; }
    void retryAlbums() override { ++retries; }

    void answer(const QString& title)
    {
        OnlineResults results;
        results.songs = Progress::Done;
        if (!title.isEmpty()) {
            Track song;
            song.title = title;
            results.found.songs = {song};
        }
        onResults(results);
    }

    QStringList queries;
    OnResults onResults;
    int retries = 0;
};

} // namespace

// Which addon answers what, and who steps in when it can't.
class AddonSourcesTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void searchesSendWhatWasTyped();
    void theHigherAddonAnswersTheSearch();
    void theFallbackAnswersWhenNoAddonDoes_data();
    void theFallbackAnswersWhenNoAddonDoes();
    void aSlowAddonLetsTheFallbackShowFirst();
    void aSlowAddonStillCountsWhenTheFallbackFindsNothing();
    void anotherSearchDropsTheFirst();
    void stationsJoinTheResults();
    void pagesOpenAtTheirAddon();
    void aPageOfARemovedAddonIsFoundByName();
    void anArtistsSectionOpensInFull();
    void radioStartsAtTheSongsOwnAddon();
    void radioKnowsNothingLikeAnEpisode();
    void radioFindsAnArtistFirst();
    void lyricsPreferTheBuiltInSource();
    void lyricsComeFromAnAddonOtherwise();
    void aListComesFromTheFirstAddonThatReadsIt();
    void aListThatCannotBeReadIsExplained();
    void manifestsFollowTheKey();
    void manifestsAreAskedAgainLater();

private:
    void search(const QString& query)
    {
        m_search->start(query, [this](const OnlineResults& results) { m_results.append(results); });
    }
    [[nodiscard]] QString shown() const
    {
        const QList<Track> songs = m_results.isEmpty() ? QList<Track>() : m_results.last().found.songs;
        return songs.isEmpty() ? QString() : songs.first().title;
    }
    template <typename T>
    [[nodiscard]] static Result<T> settled(QFuture<Result<T>> future)
    {
        return AddonsFixture::outcomeOf(std::move(future))
            .value_or(lmp::core::Failure::of(FailureKind::Unknown, QStringLiteral("never finished")));
    }
    [[nodiscard]] FakeHttpTransport& transport() { return m_addons->transport(); }

    std::unique_ptr<AddonsFixture> m_addons;
    FakeSearch m_fallback;
    bool m_fallbackOn = true;
    std::unique_ptr<AddonSearch> m_search;
    std::unique_ptr<AddonPages> m_pages;
    std::unique_ptr<AddonRadio> m_radio;
    std::unique_ptr<AddonBroadcasts> m_broadcasts;
    QList<OnlineResults> m_results;
};

void AddonSourcesTest::init()
{
    m_search.reset();
    m_broadcasts.reset();
    m_pages.reset();
    m_radio.reset();
    m_addons = std::make_unique<AddonsFixture>();
    QVERIFY(m_addons->isReady);
    m_fallback = {};
    m_fallbackOn = true;
    m_results.clear();
    const auto india = [] { return QStringLiteral("in"); };
    m_broadcasts = std::make_unique<AddonBroadcasts>(AddonBroadcasts::Dependencies{.addons = m_addons->addons,
                                                                                   .client = m_addons->addonClient,
                                                                                   .builtIn = {},
                                                                                   .builtInOn = [] { return false; }});
    m_search = std::make_unique<AddonSearch>(
        AddonSearch::Dependencies{.addons = m_addons->addons,
                                  .client = m_addons->addonClient,
                                  .fallback = m_fallback,
                                  .fallbackOn = [this] { return m_fallbackOn; },
                                  .broadcasts = *m_broadcasts,
                                  .country = india},
        std::chrono::milliseconds(50));
    m_pages = std::make_unique<AddonPages>(
        AddonPages::Dependencies{.addons = m_addons->addons, .client = m_addons->addonClient, .country = india});
    m_radio = std::make_unique<AddonRadio>(
        AddonRadio::Dependencies{.addons = m_addons->addons, .client = m_addons->addonClient, .country = india});
}

void AddonSourcesTest::searchesSendWhatWasTyped()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search).isEmpty());
    search(QStringLiteral("a+b & 50% #ü"));
    QCOMPARE(m_addons->lastQuery(), QByteArrayLiteral("country=in&q=a%2Bb%20%26%2050%25%20%23%C3%BC"));
    QCOMPARE(transport().requests.last().header("Authorization"), QByteArrayLiteral("Bearer key"));
}

void AddonSourcesTest::theHigherAddonAnswersTheSearch()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search).isEmpty());
    QVERIFY(!m_addons->add(kSecond, AddonAbility::Search).isEmpty());
    transport().script(kSearch, found("From one"));
    search(QStringLiteral("sky"));
    QTRY_COMPARE(shown(), QStringLiteral("From one"));
    QCOMPARE(m_addons->hostsAsked(kSearch), QStringList{kFirst});
    QCOMPARE(m_results.last().songs, Progress::Done);
    QVERIFY(m_fallback.queries.isEmpty());

    // It has nothing: the next one is asked.
    transport().requests.clear();
    transport().script(kSearch, FakeHttpTransport::ok(R"({"songs":[]})"));
    transport().script(kSearch, found("From two"));
    search(QStringLiteral("rare"));
    QTRY_COMPARE(shown(), QStringLiteral("From two"));
    QCOMPARE(m_addons->hostsAsked(kSearch), QStringList({kFirst, kSecond}));
}

void AddonSourcesTest::theFallbackAnswersWhenNoAddonDoes_data()
{
    QTest::addColumn<bool>("hasAddon");
    QTest::addColumn<bool>("fallbackOn");
    QTest::addColumn<QString>("title");
    QTest::newRow("an addon that is gone") << true << true << QStringLiteral("From elsewhere");
    QTest::newRow("no addon that searches") << false << true << QStringLiteral("From elsewhere");
    QTest::newRow("nobody at all") << true << false << QString();
}

void AddonSourcesTest::theFallbackAnswersWhenNoAddonDoes()
{
    QFETCH(const bool, hasAddon);
    QFETCH(const bool, fallbackOn);
    QFETCH(const QString, title);
    m_fallbackOn = fallbackOn;
    QVERIFY(!m_addons->add(kFirst, hasAddon ? AddonAbility::Search : AddonAbility::Radio).isEmpty());
    transport().script(kSearch, unreachable());
    search(QStringLiteral("sky"));
    if (fallbackOn) {
        QTRY_COMPARE(m_fallback.queries, QStringList{QStringLiteral("sky")});
        m_fallback.answer(title);
    }
    QTRY_COMPARE(m_results.last().songs, Progress::Done);
    QCOMPARE(shown(), title);
}

void AddonSourcesTest::aSlowAddonLetsTheFallbackShowFirst()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search).isEmpty());
    search(QStringLiteral("sky"));
    QTRY_COMPARE(m_fallback.queries.size(), 1);
    m_fallback.answer(QStringLiteral("From elsewhere"));
    QCOMPARE(shown(), QStringLiteral("From elsewhere"));

    // Too late: the results on screen stay.
    const qsizetype reports = m_results.size();
    QVERIFY(transport().answer(kSearch, found("From one")));
    QTest::qWait(20);
    QCOMPARE(m_results.size(), reports);
    m_search->retryAlbums();
    QCOMPARE(m_fallback.retries, 1);
}

void AddonSourcesTest::aSlowAddonStillCountsWhenTheFallbackFindsNothing()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search).isEmpty());
    search(QStringLiteral("sky"));
    QTRY_COMPARE(m_fallback.queries.size(), 1);
    m_fallback.answer({});
    QCOMPARE(m_results.last().songs, Progress::Waiting);
    QVERIFY(transport().answer(kSearch, found("From one")));
    QTRY_COMPARE(shown(), QStringLiteral("From one"));
}

void AddonSourcesTest::anotherSearchDropsTheFirst()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search).isEmpty());
    search(QStringLiteral("first"));
    search(QStringLiteral("second"));
    QVERIFY(transport().answer(kSearch, found("First")));
    QVERIFY(transport().answer(kSearch, found("Second")));
    QTRY_COMPARE(shown(), QStringLiteral("Second"));
    for (const OnlineResults& results : m_results) {
        QVERIFY(results.found.songs.isEmpty() || results.found.songs.first().title == QLatin1StringView("Second"));
    }
}

void AddonSourcesTest::stationsJoinTheResults()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search | AddonAbility::Stations).isEmpty());
    transport().script(kSearch, found("From one"));
    transport().script(kStations, FakeHttpTransport::ok(R"({"stations":[{"id":"st-1","name":"Radio One"}]})"));
    search(QStringLiteral("one"));
    QTRY_VERIFY(!m_results.isEmpty() && !m_results.last().found.stations.isEmpty()
                && !m_results.last().found.songs.isEmpty());
}

void AddonSourcesTest::pagesOpenAtTheirAddon()
{
    QVERIFY(!m_addons->add(kFirst, kPages).isEmpty());
    const QString second = m_addons->add(kSecond, kPages);
    const auto identity =
        lmp::core::addon::addonPageIdentity({second, AddonItemKind::Album, QStringLiteral("b/1")}, QStringLiteral("Sky"));
    transport().script(QStringLiteral("/v1/albums/b/1"),
                       FakeHttpTransport::ok(R"({"id":"b/1","title":"Sky","artists":["One"],"songs":[]})"));
    const auto page = settled(m_pages->list(identity, {}));
    QVERIFY(page.isOk());
    QCOMPARE(page.value().item.title, QStringLiteral("Sky"));
    QCOMPARE(transport().requests.last().url.host(), kSecond);
    QCOMPARE(transport().requests.last().url.path(QUrl::FullyEncoded), QStringLiteral("/v1/albums/b%2F1"));
}

void AddonSourcesTest::aPageOfARemovedAddonIsFoundByName()
{
    QVERIFY(!m_addons->add(kFirst, kPages).isEmpty());
    const auto album = lmp::core::addon::addonPageIdentity(
        {QStringLiteral("removed"), AddonItemKind::Album, QStringLiteral("b9")}, QStringLiteral("Sky"));
    transport().script(kSearch, FakeHttpTransport::ok(R"({"songs":[],"albums":[)"
                                                      R"({"id":"x","title":"Sky","artists":["Somebody Else"]},)"
                                                      R"({"id":"y","title":"sky","artists":["One"]}]})"));
    transport().script(QStringLiteral("/v1/albums/y"),
                       FakeHttpTransport::ok(R"({"id":"y","title":"Sky","artists":["One"],"songs":[]})"));
    const auto page = settled(m_pages->list(album, QStringLiteral("One, Two")));
    QVERIFY(page.isOk());
    QCOMPARE(page.value().item.catalogId, QStringLiteral("y"));

    // A list has no name that says enough.
    const auto playlist = lmp::core::addon::addonPageIdentity(
        {QStringLiteral("removed"), AddonItemKind::Playlist, QStringLiteral("p9")}, QStringLiteral("Calm"));
    transport().requests.clear();
    QCOMPARE(settled(m_pages->list(playlist, {})).failure().kind, FailureKind::NotFound);
    QVERIFY(transport().requests.isEmpty());
}

void AddonSourcesTest::anArtistsSectionOpensInFull()
{
    const QString addon = m_addons->add(kFirst, kPages);
    const auto artist =
        lmp::core::addon::addonPageIdentity({addon, AddonItemKind::Artist, QStringLiteral("a1")}, QStringLiteral("One"));
    const auto page = FakeHttpTransport::ok(
        R"({"id":"a1","name":"One","songs":[],"albums":[{"id":"b1","title":"Sky","artists":["One"]}]})");
    transport().script(QStringLiteral("/v1/artists/a1"), page);
    const auto albums = settled(
        m_pages->artistSection(artist, lmp::core::catalog::ArtistSection::Albums, QStringLiteral("All albums")));
    QVERIFY(albums.isOk());
    QCOMPARE(albums.value().title, QStringLiteral("All albums"));
    QCOMPARE(albums.value().items.size(), 1);

    transport().script(QStringLiteral("/v1/artists/a1"), page);
    const auto singles =
        settled(m_pages->artistSection(artist, lmp::core::catalog::ArtistSection::Singles, QStringLiteral("Singles")));
    QCOMPARE(singles.failure().kind, FailureKind::NotFound);
}

void AddonSourcesTest::radioStartsAtTheSongsOwnAddon()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Radio).isEmpty());
    const QString second = m_addons->add(kSecond, AddonAbility::Radio);
    transport().script(kRadio, unreachable());
    transport().script(kRadio, AddonsFixture::songs({AddonsFixture::songJson("n1", "Next")}));
    const auto next = settled(m_radio->like(AddonsFixture::addonSong(second, QStringLiteral("s/1"))));
    QVERIFY(next.isOk());
    QCOMPARE(next.value().first().title, QStringLiteral("Next"));
    QCOMPARE(m_addons->hostsAsked(kRadio), QStringList({kSecond, kFirst}));
    // The id means nothing to the other addon: it gets the song's name.
    QCOMPARE(transport().requests.first().body,
             QByteArrayLiteral(R"({"artists":["Example Artist"],"songId":"s/1","title":"Blue Sky"})"));
    QCOMPARE(m_addons->lastBody(), QByteArrayLiteral(R"({"artists":["Example Artist"],"title":"Blue Sky"})"));
}

void AddonSourcesTest::radioKnowsNothingLikeAnEpisode()
{
    const QString addon = m_addons->add(kFirst, AddonAbility::Radio);
    for (const AddonSongKind kind : {AddonSongKind::Episode, AddonSongKind::Station}) {
        const auto next = settled(m_radio->like(AddonsFixture::addonSong(addon, QStringLiteral("e1"), kind)));
        QCOMPARE(next.failure().kind, FailureKind::NotFound);
    }
    QVERIFY(transport().requests.isEmpty());
}

void AddonSourcesTest::radioFindsAnArtistFirst()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search | AddonAbility::Radio).isEmpty());
    transport().script(kSearch, FakeHttpTransport::ok(
                                    R"({"songs":[],"artists":[{"id":"a0","name":"One Too"},{"id":"a1","name":"ONE"}]})"));
    transport().script(kRadio, AddonsFixture::songs({AddonsFixture::songJson("n1", "Next")}));
    QVERIFY(settled(m_radio->likeArtist(QStringLiteral("One"))).isOk());
    QCOMPARE(m_addons->lastBody(), QByteArrayLiteral(R"({"artistId":"a1"})"));

    transport().script(kSearch, FakeHttpTransport::ok(R"({"songs":[],"artists":[]})"));
    QCOMPARE(settled(m_radio->likeArtist(QStringLiteral("One"))).failure().kind, FailureKind::NotFound);
}

void AddonSourcesTest::lyricsPreferTheBuiltInSource()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Lyrics).isEmpty());
    LyricsResult timed;
    timed.found = true;
    timed.plain = QStringLiteral("Built in");
    LyricsResult builtIn = timed;
    AddonLyricsFinder finder({.addons = m_addons->addons,
                              .client = m_addons->addonClient,
                              .builtIn =
                                  [&builtIn](const LyricsQuery&) {
                                      return QtFuture::makeReadyValueFuture(AddonLyricsFinder::Outcome(builtIn));
                                  },
                              .builtInOn = [] { return true; }});
    LyricsQuery query;
    query.title = QStringLiteral("Blue Sky");
    QCOMPARE(settled(finder.find(query)).value().plain, QStringLiteral("Built in"));
    QVERIFY(transport().requests.isEmpty());

    builtIn = {};
    transport().script(kLyrics, FakeHttpTransport::ok(R"({"text":"From an addon","source":"Somebody"})"));
    const auto words = settled(finder.find(query));
    QCOMPARE(words.value().plain, QStringLiteral("From an addon"));
    QCOMPARE(words.value().source, QStringLiteral("Somebody"));

    // Nobody has them: that is an answer, not a failure.
    transport().script(kLyrics, FakeHttpTransport::failed(FailureKind::NotFound, 404));
    const auto none = settled(finder.find(query));
    QVERIFY(none.isOk());
    QVERIFY(!none.value().found);
}

void AddonSourcesTest::lyricsComeFromAnAddonOtherwise()
{
    const QString addon = m_addons->add(kFirst, AddonAbility::Lyrics);
    int builtInAsked = 0;
    AddonLyricsFinder finder({.addons = m_addons->addons,
                              .client = m_addons->addonClient,
                              .builtIn =
                                  [&builtInAsked](const LyricsQuery&) {
                                      ++builtInAsked;
                                      return QtFuture::makeReadyValueFuture(AddonLyricsFinder::Outcome(LyricsResult()));
                                  },
                              .builtInOn = [] { return false; }});
    LyricsQuery query;
    query.title = QStringLiteral("Blue Sky");
    query.addonSongUrl = AddonsFixture::addonSong(addon, QStringLiteral("s1")).sourceUrl;
    transport().script(kLyrics, FakeHttpTransport::ok(R"({"text":"Words"})"));
    QCOMPARE(settled(finder.find(query)).value().plain, QStringLiteral("Words"));
    QVERIFY(m_addons->lastBody().contains(R"("songId":"s1")"));
    QCOMPARE(builtInAsked, 0);

    // Nobody sings in a podcast.
    transport().requests.clear();
    query.addonSongUrl = AddonsFixture::addonSong(addon, QStringLiteral("e1"), AddonSongKind::Episode).sourceUrl;
    QVERIFY(!settled(finder.find(query)).value().found);
    QVERIFY(transport().requests.isEmpty());
}

void AddonSourcesTest::aListComesFromTheFirstAddonThatReadsIt()
{
    const QString kImport = QStringLiteral("/v1/import");
    const QString link = QStringLiteral("https://music.example.test/list?id=1");
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Import).isEmpty());
    QVERIFY(!m_addons->add(kSecond, AddonAbility::Import).isEmpty());
    QByteArrayList entries;
    for (int number = 0; number < 182; ++number) {
        entries.append(AddonsFixture::songJson("s" + QByteArray::number(number), "Song " + QByteArray::number(number)));
    }
    transport().script(kImport, FakeHttpTransport::failed(FailureKind::InvalidResponse, 400));
    transport().script(kImport, FakeHttpTransport::ok(R"({"id":"p1","title":"Calm","owner":"Somebody","songs":[)"
                                                      + entries.join(',') + "]}"));
    const auto list =
        settled(lmp::core::addon::importFromAddons(this, m_addons->addons, m_addons->addonClient, link));
    QVERIFY(list.isOk());
    QCOMPARE(m_addons->hostsAsked(kImport), QStringList({kFirst, kSecond}));
    QCOMPARE(m_addons->lastBody(), QByteArray(R"({"url":")" + link.toLatin1() + R"("})"));
    QCOMPARE(list.value().title, QStringLiteral("Calm"));
    QCOMPARE(list.value().sourceUrl, link);
    QCOMPARE(list.value().tracks.size(), 182);
    QCOMPARE(list.value().tracks.last().title, QStringLiteral("Song 181"));
}

void AddonSourcesTest::aListThatCannotBeReadIsExplained()
{
    const QString kImport = QStringLiteral("/v1/import");
    const auto textAfter = [this, kImport](int firstStatus, int secondStatus) {
        const auto refusal = [](int status) {
            const FailureKind kind = status == 404 ? FailureKind::NotFound
                : status == 400                    ? FailureKind::InvalidResponse
                                                   : FailureKind::Server;
            return FakeHttpTransport::failed(kind, status);
        };
        transport().script(kImport, refusal(firstStatus));
        transport().script(kImport, refusal(secondStatus));
        const auto list = settled(lmp::core::addon::importFromAddons(this, m_addons->addons, m_addons->addonClient,
                                                                     QStringLiteral("https://music.example.test/list")));
        return list ? QString() : lmp::core::addon::importFailureText(list.failure());
    };
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Import).isEmpty());
    QVERIFY(!m_addons->add(kSecond, AddonAbility::Import).isEmpty());

    QVERIFY(textAfter(404, 400).contains(QStringLiteral("private")));
    QVERIFY(textAfter(400, 404).contains(QStringLiteral("private")));
    QVERIFY(textAfter(400, 400).contains(QStringLiteral("None of your addons")));
    QVERIFY(textAfter(502, 400).contains(QStringLiteral("later")));
}

void AddonSourcesTest::manifestsFollowTheKey()
{
    const QString addon = m_addons->add(kFirst, AddonAbility::Search);
    AddonManifests manifests({m_addons->addons, m_addons->addonClient, m_addons->modes, m_addons->clock});
    manifests.refresh();
    QCOMPARE(transport().requests.last().header("Authorization"), QByteArrayLiteral("Bearer key"));
    // The owner switched the search off for this key, and radio on.
    const QByteArray less = R"({"name":"One","contract":1,"capabilities":["match","stream","radio"],"logo":"/logo.svg"})";
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::ok(less)));
    QTRY_COMPARE(m_addons->addons.abilitiesOf(addon), AddonAbilities(AddonAbility::Radio));
    QCOMPARE(m_addons->addons.addons().first().logoUrl, QStringLiteral("https://one.example.test/logo.svg"));

    // Another key: asked at once, and the answer for the old one is dropped.
    transport().script(QStringLiteral("/v1/match"), FakeHttpTransport::failed(FailureKind::InvalidResponse, 400));
    QVERIFY(AddonsFixture::outcomeOf(m_addons->addons.changeKey(addon, QStringLiteral("other key"), lmp::core::addon::KeyCheck::Ask)));
    QCOMPARE(transport().waitingCount(kManifest), 1);
    QCOMPARE(transport().requests.last().header("Authorization"), QByteArrayLiteral("Bearer other key"));
}

void AddonSourcesTest::manifestsAreAskedAgainLater()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::Search).isEmpty());
    AddonManifests manifests({m_addons->addons, m_addons->addonClient, m_addons->modes, m_addons->clock});
    manifests.refresh();
    manifests.refresh();
    QCOMPARE(transport().requestCount(kManifest), 1);
    // It did not answer: what is known of it stays.
    QVERIFY(transport().answer(kManifest, unreachable()));
    QCOMPARE(m_addons->addons.abilities(), AddonAbilities(AddonAbility::Search));

    m_addons->clock.advance(static_cast<std::uint64_t>(AddonManifests::RefreshInterval.count()));
    manifests.refresh();
    QCOMPARE(transport().requestCount(kManifest), 2);

    // Offline nobody is asked.
    m_addons->clock.advance(static_cast<std::uint64_t>(AddonManifests::RefreshInterval.count()));
    QVERIFY(m_addons->modes.setMode(lmp::core::mode::SourceMode::LocalOnly));
    manifests.refresh();
    QCOMPARE(transport().requestCount(kManifest), 2);
}

QTEST_GUILESS_MAIN(AddonSourcesTest)
#include "tst_addon_sources.moc"
