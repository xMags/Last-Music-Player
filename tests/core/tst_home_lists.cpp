#include <QTest>

#include <memory>

#include "AddonsFixture.h"
#include "core/addon/AddonHomeRows.h"
#include "core/addon/HomeLists.h"
#include "core/melometa/DailyLists.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::Track;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddonAudience;
using lmp::core::addon::AddonHomeRows;
using lmp::core::addon::HomeLists;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::Shelf;
using lmp::core::melometa::DailyLists;
using lmp::test::AddonsFixture;
using lmp::test::FakeHttpTransport;

namespace {

const QString kHome = QStringLiteral("/v1/home");
const QString kMoods = QStringLiteral("/v1/moods");
const QString kFirst = QStringLiteral("one.example.test");
const QString kSecond = QStringLiteral("two.example.test");

QByteArray row(const QByteArray& category, const QByteArray& title, const QByteArray& country, const QByteArray& entries)
{
    return R"({"id":"r-)" + category + R"(","category":")" + category + R"(","title":")" + title + R"(","country":")"
        + country + R"(",)" + entries + "}";
}

FakeHttpTransport::Outcome rows(const QByteArrayList& all)
{
    return FakeHttpTransport::ok(R"({"rows":[)" + all.join(',') + "]}");
}

QByteArray topSongs(const QByteArray& title, const QByteArray& country = "in")
{
    return row("top-songs", "Charts", country, R"("songs":[)" + AddonsFixture::songJson("s1", title) + "]");
}

QByteArray newReleases(const QByteArray& title)
{
    return row("new-releases", "New", "in", R"("albums":[{"id":"b1","title":")" + title + R"(","artists":["One"]}])");
}

// Stands for Melometa: a song in every list it has.
class FakeLists final : public lmp::core::melometa::DailyListsSource {
public:
    using Lists = Result<DailyLists>;

    QFuture<Lists> load() override { return load(QString()); }
    QFuture<Lists> load(const QString& country) override
    {
        asked.append(country);
        DailyLists lists = DailyLists::named();
        lists.country = hasCountry ? country : QString();
        lists.countries = {{.code = QStringLiteral("br"), .artists = {}}};
        for (Shelf* shelf : {&lists.topSongs, &lists.newReleases, &lists.popularArtists, &lists.popularAlbums}) {
            CatalogItem item;
            item.title = QStringLiteral("Melometa's");
            shelf->items = {item};
        }
        Shelf genre;
        genre.id = QStringLiteral("genre-rock");
        genre.title = QStringLiteral("Rock");
        lists.genres = {genre};
        return QtFuture::makeReadyValueFuture(Lists(lists));
    }

    QStringList asked;
    bool hasCountry = true;
};

} // namespace

// Who fills which of Home's lists.
class HomeListsTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void eachListComesFromTheHighestAddonThatHasIt();
    void addonsHaveListsMelometaLacks();
    void melometaFillsTheRest();
    void withoutMelometaOnlyAddonsCount();
    void aSlowAddonHoldsHomeUpOnlyForAWhile();
    void tilesComeFromOneAddonAndOpenThere();
    void aCountrysPageHasNoWorldLists();
    void countriesOfBothAreListed();

private:
    [[nodiscard]] DailyLists loadLists()
    {
        return AddonsFixture::outcomeOf(m_lists->load())
            .value_or(lmp::core::Failure::of(FailureKind::Unknown, QStringLiteral("never finished")))
            .valueOr({});
    }
    [[nodiscard]] static QString first(const Shelf& shelf)
    {
        return shelf.items.isEmpty() ? QString() : shelf.items.first().title;
    }
    [[nodiscard]] FakeHttpTransport& transport() { return m_addons->transport(); }

    std::unique_ptr<AddonsFixture> m_addons;
    FakeLists m_melometa;
    bool m_melometaOn = true;
    std::unique_ptr<AddonHomeRows> m_rows;
    std::unique_ptr<HomeLists> m_lists;
};

void HomeListsTest::init()
{
    m_lists.reset();
    m_rows.reset();
    m_addons = std::make_unique<AddonsFixture>();
    m_melometa = {};
    m_melometaOn = true;
    m_rows = std::make_unique<AddonHomeRows>(AddonHomeRows::Dependencies{
        .addons = m_addons->addons,
        .client = m_addons->addonClient,
        .mode = m_addons->modes,
        .clock = m_addons->clock,
        .audience = [] { return AddonAudience{QStringLiteral("in"), QStringLiteral("hi")}; }});
    m_lists = std::make_unique<HomeLists>(HomeLists::Dependencies{.melometa = m_melometa,
                                                                  .melometaOn = [this] { return m_melometaOn; },
                                                                  .addons = *m_rows,
                                                                  .country = [] { return QStringLiteral("in"); }},
                                          std::chrono::milliseconds(100));
}

void HomeListsTest::eachListComesFromTheHighestAddonThatHasIt()
{
    // Asked again when the second is added.
    transport().script(kHome, rows({topSongs("From one")}));
    const QString first1 = m_addons->add(kFirst, AddonAbility::HomeRows);
    transport().script(kHome, rows({topSongs("From one")}));
    transport().script(kHome, rows({topSongs("From two"), newReleases("From two")}));
    QVERIFY(!m_addons->add(kSecond, AddonAbility::HomeRows).isEmpty());

    DailyLists lists = loadLists();
    QCOMPARE(first(lists.topSongs), QStringLiteral("From one"));
    QCOMPARE(first(lists.newReleases), QStringLiteral("From two"));
    QCOMPARE(lists.country, QStringLiteral("in"));
    QCOMPARE(lists.topSongs.country, QStringLiteral("in"));
    // They fill the app's own rows, not rows of their own.
    QVERIFY(m_rows->rows().isEmpty());

    m_addons->addons.setEnabled(first1, false);
    lists = loadLists();
    QCOMPARE(first(lists.topSongs), QStringLiteral("From two"));
}

void HomeListsTest::addonsHaveListsMelometaLacks()
{
    const QByteArray playlist = R"("playlists":[{"id":"p1","title":"Tamil"}])";
    transport().script(kHome, rows({row("new-songs", "Fresh", "", R"("songs":[)" + AddonsFixture::songJson("s1", "Dawn") + "]"),
                                    row("biggest-hits", "Hits", "", playlist),
                                    row("genre-charts", "Charts", "in", playlist)}));
    QVERIFY(!m_addons->add(kFirst, AddonAbility::HomeRows).isEmpty());
    const DailyLists lists = loadLists();
    QCOMPARE(first(lists.newSongs), QStringLiteral("Dawn"));
    QCOMPARE(lists.newSongs.title, QStringLiteral("New Songs"));
    QCOMPARE(first(lists.biggestHits), QStringLiteral("Tamil"));
    QCOMPARE(first(lists.genreCharts), QStringLiteral("Tamil"));
    QVERIFY(m_rows->rows().isEmpty());
}

void HomeListsTest::melometaFillsTheRest()
{
    transport().script(kHome, rows({topSongs("From one")}));
    QVERIFY(!m_addons->add(kFirst, AddonAbility::HomeRows).isEmpty());
    const DailyLists lists = loadLists();
    QCOMPARE(first(lists.topSongs), QStringLiteral("From one"));
    QCOMPARE(first(lists.newReleases), QStringLiteral("Melometa's"));
    QCOMPARE(lists.genres.size(), 1);
}

void HomeListsTest::withoutMelometaOnlyAddonsCount()
{
    m_melometaOn = false;
    transport().script(kHome, rows({topSongs("From one", "")}));
    QVERIFY(!m_addons->add(kFirst, AddonAbility::HomeRows).isEmpty());
    const DailyLists lists = loadLists();
    QCOMPARE(first(lists.topSongs), QStringLiteral("From one"));
    // The addon's chart is the world's.
    QVERIFY(lists.topSongs.country.isEmpty());
    QVERIFY(lists.newReleases.items.isEmpty());
    QVERIFY(m_melometa.asked.isEmpty());
}

void HomeListsTest::aSlowAddonHoldsHomeUpOnlyForAWhile()
{
    QVERIFY(!m_addons->add(kFirst, AddonAbility::HomeRows).isEmpty());
    QCOMPARE(first(loadLists().topSongs), QStringLiteral("Melometa's"));
    QVERIFY(transport().answer(kHome, rows({topSongs("From one")})));
    QTRY_COMPARE(first(loadLists().topSongs), QStringLiteral("From one"));
}

void HomeListsTest::tilesComeFromOneAddonAndOpenThere()
{
    transport().script(kMoods, FakeHttpTransport::ok(
        R"({"moods":[{"id":"chill/1","title":"Chill"}],"genres":[{"id":"pop","title":"Pop"}]})"));
    const QString addon = m_addons->add(kFirst, AddonAbility::Moods);
    const DailyLists lists = loadLists();
    QCOMPARE(lists.moods.size(), 1);
    QCOMPARE(lists.genres.first().title, QStringLiteral("Pop"));
    QCOMPARE(lists.moods.first().id, AddonHomeRows::TilePrefix + addon + QStringLiteral(":chill/1"));

    transport().script(QStringLiteral("/v1/moods/chill/1"),
                       FakeHttpTransport::ok(R"({"title":"Chill","rows":[{"title":"","playlists":[{"id":"p1","title":"Calm"}]}]})"));
    const auto page = AddonsFixture::outcomeOf(m_rows->moodPage(lists.moods.first().id));
    QVERIFY(page && page->isOk());
    QCOMPARE(page->value().title, QStringLiteral("Chill"));
    QCOMPARE(m_addons->lastQuery(), QByteArrayLiteral("country=in&language=hi"));

    QVERIFY(m_addons->addons.removeAll());
    const auto gone = AddonsFixture::outcomeOf(m_rows->moodPage(lists.moods.first().id));
    QCOMPARE(gone->failure().kind, FailureKind::NotFound);
}

void HomeListsTest::aCountrysPageHasNoWorldLists()
{
    m_melometa.hasCountry = false;
    transport().script(kHome, rows({topSongs("From one")}));
    QVERIFY(!m_addons->add(kFirst, AddonAbility::HomeRows).isEmpty());
    transport().script(kHome, rows({topSongs("Brazil's", "br")}));
    const auto lists = AddonsFixture::outcomeOf(m_lists->load(QStringLiteral("br")));
    QVERIFY(lists && lists->isOk());
    QCOMPARE(m_addons->lastQuery(), QByteArrayLiteral("country=br"));
    QCOMPARE(first(lists->value().topSongs), QStringLiteral("Brazil's"));
    QCOMPARE(lists->value().country, QStringLiteral("br"));
    QVERIFY(lists->value().newReleases.items.isEmpty());
}

void HomeListsTest::countriesOfBothAreListed()
{
    transport().script(kHome, rows({row("countries", "Around the world", "", R"("countries":["in","br"])")}));
    QVERIFY(!m_addons->add(kFirst, AddonAbility::HomeRows).isEmpty());
    QCOMPARE(loadLists().countryCodes(), QStringList({QStringLiteral("br"), QStringLiteral("in")}));
}

QTEST_GUILESS_MAIN(HomeListsTest)
#include "tst_home_lists.moc"
