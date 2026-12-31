#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "AddonsFixture.h"
#include "core/addon/AddonPages.h"
#include "core/addon/AddonRadio.h"
#include "core/addon/PersonalRows.h"

using lmp::core::FailureKind;
using lmp::core::HomeMix;
using lmp::core::Track;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddonHomeRow;
using lmp::core::addon::AddonPages;
using lmp::core::addon::AddonRadio;
using lmp::core::addon::AddonSongKind;
using lmp::core::addon::ListenerTaste;
using lmp::core::addon::PersonalRows;
using lmp::test::AddonsFixture;
using lmp::test::FakeHttpTransport;

namespace {

const QString kSearch = QStringLiteral("/v1/search");
const QString kRadio = QStringLiteral("/v1/radio");
const QString kArtist = QStringLiteral("/v1/artists/a1");
const QString kHost = QStringLiteral("one.example.test");

FakeHttpTransport::Outcome songs(const QByteArrayList& titles)
{
    QByteArrayList entries;
    for (const QByteArray& title : titles) {
        entries.append(AddonsFixture::songJson("id-" + title, title));
    }
    return AddonsFixture::songs(entries);
}

FakeHttpTransport::Outcome theArtist()
{
    return FakeHttpTransport::ok(R"({"songs":[],"artists":[{"id":"a1","name":"One"}]})");
}

FakeHttpTransport::Outcome artistPage(const QByteArrayList& albums)
{
    return FakeHttpTransport::ok(R"({"id":"a1","name":"One","songs":[],"albums":[)" + albums.join(',') + "]}");
}

QByteArray album(const QByteArray& title, int year)
{
    return R"({"id":"b-)" + title + R"(","title":")" + title + R"(","artists":["One"],"year":)" + QByteArray::number(year)
        + "}";
}

Track song(const QString& title)
{
    Track track;
    track.title = title;
    track.artist = QStringLiteral("Example Artist");
    track.sourceKind = QStringLiteral("remote");
    track.sourceUrl = QStringLiteral("https://music.example.test/") + title;
    return track;
}

QStringList titlesOf(const QList<Track>& tracks)
{
    QStringList titles;
    for (const Track& track : tracks) {
        titles.append(track.title);
    }
    return titles;
}

} // namespace

// The rows and mixes made from the listener's own music.
class PersonalRowsTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void showsSongsLikeTheLastOne();
    void mixesMusicOfAFavouriteArtist();
    void findsNewSongsOnly();
    void showsWhatFavouritesBroughtOutLately();
    void whatIsLookedForHasItsPlace();
    void asksOneQuestionAfterAnother();
    void asksOncePerDay();
    void asksAgainWhatFailed();
    void doesNotRepeatWhatNobodyKnows();
    void asksOnlyWhatTheAddonOffers();
    void forgetsWithAnotherSource();

private:
    [[nodiscard]] QString rowTitle(qsizetype index) const { return m_rows->rows().value(index).title; }
    [[nodiscard]] FakeHttpTransport& transport() { return m_addons->transport(); }

    std::unique_ptr<AddonsFixture> m_addons;
    std::unique_ptr<AddonRadio> m_radio;
    std::unique_ptr<AddonPages> m_pages;
    std::unique_ptr<PersonalRows> m_rows;
    QDate m_today;
    QList<Track> m_library;
};

void PersonalRowsTest::init()
{
    m_rows.reset();
    m_radio.reset();
    m_pages.reset();
    m_addons = std::make_unique<AddonsFixture>();
    m_today = QDate(2026, 12, 26);
    m_library.clear();
    m_radio = std::make_unique<AddonRadio>(AddonRadio::Dependencies{
        .addons = m_addons->addons, .client = m_addons->addonClient, .country = [] { return QString(); }});
    m_pages = std::make_unique<AddonPages>(AddonPages::Dependencies{
        .addons = m_addons->addons, .client = m_addons->addonClient, .country = [] { return QString(); }});
    m_rows = std::make_unique<PersonalRows>(PersonalRows::Dependencies{.addons = m_addons->addons,
                                                                       .radio = *m_radio,
                                                                       .pages = *m_pages,
                                                                       .today = [this] { return m_today; },
                                                                       .library = [this] { return m_library; }});
}

void PersonalRowsTest::showsSongsLikeTheLastOne()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio).isEmpty());
    transport().script(kRadio, songs({"Next", "Other"}));
    m_rows->load({.lastPlayed = song(QStringLiteral("Blue Sky | A Film")), .artists = {}, .songs = {}});
    QTRY_COMPARE(m_rows->rows().size(), 1);
    QCOMPARE(rowTitle(0), QStringLiteral("More like Blue Sky"));
    const QString key = m_rows->rows().first().key;
    QCOMPARE(m_rows->row(key)->shelf.items.size(), 2);

    // The same song again asks nobody; the next one does.
    m_rows->load({.lastPlayed = song(QStringLiteral("Blue Sky | A Film")), .artists = {}, .songs = {}});
    QCOMPARE(transport().requestCount(kRadio), 1);
    transport().script(kRadio, songs({}));
    m_rows->load({.lastPlayed = song(QStringLiteral("Grey Sea")), .artists = {}, .songs = {}});
    QTRY_VERIFY(m_rows->rows().isEmpty());
}

void PersonalRowsTest::mixesMusicOfAFavouriteArtist()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio | AddonAbility::Search).isEmpty());
    transport().script(kSearch, theArtist());
    transport().script(kRadio, songs({"Next", "Other"}));
    m_rows->load({.lastPlayed = {}, .artists = {QStringLiteral("One")}, .songs = {}});
    QTRY_COMPARE(m_rows->mixes().size(), 1);
    const HomeMix mix = m_rows->mixes().first();
    QCOMPARE(mix.title, QStringLiteral("One Mix"));
    QCOMPARE(mix.id, QStringLiteral("personal:artist:one"));
    QCOMPARE(mix.cover, QStringLiteral("braid"));
    QCOMPARE(mix.tracks.size(), 2);
}

void PersonalRowsTest::findsNewSongsOnly()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio).isEmpty());
    m_library = {song(QStringLiteral("Known")), song(QStringLiteral("Seed A")), song(QStringLiteral("Seed B"))};
    transport().script(kRadio, songs({"Known", "First A", "Both"}));
    transport().script(kRadio, songs({"First B", "Both", "Last B"}));
    m_rows->load({.lastPlayed = {}, .artists = {}, .songs = m_library.mid(1)});
    QTRY_COMPARE(m_rows->mixes().size(), 1);
    // In turns, each song once, none from the library.
    QCOMPARE(titlesOf(m_rows->mixes().first().tracks),
             QStringList({QStringLiteral("First B"), QStringLiteral("First A"), QStringLiteral("Both"),
                          QStringLiteral("Last B")}));
}

void PersonalRowsTest::showsWhatFavouritesBroughtOutLately()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Pages | AddonAbility::Search).isEmpty());
    transport().script(kSearch, theArtist());
    transport().script(kArtist, artistPage({album("Old", 2019), album("Last year", 2025), album("New", 2026)}));
    m_rows->load({.lastPlayed = {}, .artists = {QStringLiteral("One")}, .songs = {}});
    QTRY_COMPARE(m_rows->rows().size(), 1);
    QCOMPARE(m_rows->rows().first().shelf.items.size(), 1);
    QCOMPARE(m_rows->rows().first().shelf.items.first().title, QStringLiteral("New"));

    // Early in the year last year's still count.
    m_today = QDate(2026, 2, 1);
    transport().script(kSearch, theArtist());
    transport().script(kArtist, artistPage({album("Old", 2019), album("Last year", 2025), album("New", 2026)}));
    m_rows->load({.lastPlayed = {}, .artists = {QStringLiteral("One")}, .songs = {}});
    QTRY_VERIFY(!m_rows->rows().isEmpty() && m_rows->rows().first().shelf.items.size() == 2);
}

void PersonalRowsTest::whatIsLookedForHasItsPlace()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio | AddonAbility::Pages | AddonAbility::Search).isEmpty());
    const auto places = [this] {
        QStringList titles;
        for (const lmp::core::addon::AddonHomeRow& row : m_rows->rowsAndPlaces()) {
            titles.append(row.title + (row.isToCome ? QStringLiteral(" ...") : QString()));
        }
        return titles;
    };
    QSignalSpy changed(m_rows.get(), &PersonalRows::changed);
    m_rows->load({.lastPlayed = song(QStringLiteral("Blue Sky")), .artists = {QStringLiteral("One")}, .songs = {}});
    QCOMPARE(places(), (QStringList{QStringLiteral("More like Blue Sky ..."), QStringLiteral("New from artists you love ...")}));
    QVERIFY(m_rows->rows().isEmpty());

    QVERIFY(transport().answer(kRadio, songs({"Next"})));
    QTRY_COMPARE(places(), (QStringList{QStringLiteral("More like Blue Sky"), QStringLiteral("New from artists you love ...")}));

    // Nothing new from anybody: the place goes, and Home hears of it.
    transport().script(kSearch, theArtist());
    transport().script(kArtist, artistPage({album("Old", 2019)}));
    transport().script(kRadio, songs({}));
    changed.clear();
    while (transport().waitingCount(kSearch) > 0) {
        QVERIFY(transport().answer(kSearch, theArtist()));
        QCoreApplication::processEvents();
    }
    QTRY_COMPARE(places(), QStringList{QStringLiteral("More like Blue Sky")});
    QVERIFY(!changed.isEmpty());
}

void PersonalRowsTest::asksOneQuestionAfterAnother()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio).isEmpty());
    m_rows->load({.lastPlayed = song(QStringLiteral("Last")),
                  .artists = {},
                  .songs = {song(QStringLiteral("A")), song(QStringLiteral("B"))}});
    QCOMPARE(transport().waitingCount(kRadio), 1);
    // About one song, and nothing about whose it is.
    QCOMPARE(m_addons->lastBody(), QByteArrayLiteral(R"({"artists":["Example Artist"],"title":"Last"})"));
    // One that fails does not hold up the rest.
    QVERIFY(transport().answer(kRadio, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_COMPARE(transport().requestCount(kRadio), 2);
    QCOMPARE(transport().waitingCount(kRadio), 1);
    QVERIFY(transport().answer(kRadio, songs({"New A"})));
    QTRY_COMPARE(transport().requestCount(kRadio), 3);
    QVERIFY(m_rows->mixes().isEmpty());
    QVERIFY(transport().answer(kRadio, songs({"New B"})));
    QTRY_COMPARE(m_rows->mixes().size(), 1);
}

void PersonalRowsTest::asksOncePerDay()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio).isEmpty());
    const ListenerTaste taste{.lastPlayed = {}, .artists = {}, .songs = {song(QStringLiteral("A"))}};
    transport().script(kRadio, songs({"New"}));
    m_rows->load(taste);
    QTRY_COMPARE(m_rows->mixes().size(), 1);

    // Another like during the day changes nothing.
    ListenerTaste more = taste;
    more.songs.prepend(song(QStringLiteral("B")));
    m_rows->load(more);
    QCOMPARE(transport().requestCount(kRadio), 1);

    QSignalSpy changed(m_rows.get(), &PersonalRows::mixesChanged);
    m_today = m_today.addDays(1);
    m_rows->load(taste);
    QCOMPARE(transport().requestCount(kRadio), 2);
    QCOMPARE(changed.count(), 1);
    QVERIFY(m_rows->mixes().isEmpty());
}

void PersonalRowsTest::asksAgainWhatFailed()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio).isEmpty());
    const ListenerTaste taste{.lastPlayed = song(QStringLiteral("Last")),
                              .artists = {},
                              .songs = {song(QStringLiteral("A")), song(QStringLiteral("B"))}};
    // The addon answers one question and is gone for the others.
    transport().script(kRadio, FakeHttpTransport::failed(FailureKind::Network));
    transport().script(kRadio, songs({"First"}));
    transport().script(kRadio, FakeHttpTransport::failed(FailureKind::Network));
    m_rows->load(taste);
    QTRY_COMPARE(m_rows->mixes().size(), 1);
    QVERIFY(m_rows->rows().isEmpty());

    transport().script(kRadio, songs({"Next"}));
    transport().script(kRadio, songs({"Second"}));
    m_rows->load(taste);
    QTRY_COMPARE(m_rows->rows().size(), 1);
    // The mix keeps what the first answer brought.
    QTRY_COMPARE(titlesOf(m_rows->mixes().first().tracks),
                 QStringList({QStringLiteral("First"), QStringLiteral("Second")}));
    m_rows->load(taste);
    QCOMPARE(transport().requestCount(kRadio), 5);
}

void PersonalRowsTest::doesNotRepeatWhatNobodyKnows()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio).isEmpty());
    const ListenerTaste taste{.lastPlayed = song(QStringLiteral("Last")), .artists = {}, .songs = {}};
    transport().script(kRadio, FakeHttpTransport::failed(FailureKind::NotFound, 404));
    QSignalSpy changed(m_rows.get(), &PersonalRows::changed);
    m_rows->load(taste);
    QTRY_VERIFY(!changed.isEmpty());
    m_rows->load(taste);
    QCOMPARE(transport().requestCount(kRadio), 1);
}

void PersonalRowsTest::asksOnlyWhatTheAddonOffers()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Search).isEmpty());
    const ListenerTaste taste{.lastPlayed = song(QStringLiteral("Last")),
                              .artists = {QStringLiteral("One")},
                              .songs = {song(QStringLiteral("A"))}};
    m_rows->load(taste);
    QVERIFY(transport().requests.isEmpty());

    // It learned to do more meanwhile.
    lmp::core::addon::AddonManifest manifest;
    manifest.abilities = AddonAbility::Search | AddonAbility::Radio;
    m_addons->addons.setManifest(m_addons->addons.addons().first().id, manifest);
    m_rows->load(taste);
    QCOMPARE(transport().requests.size(), 1);
}

void PersonalRowsTest::forgetsWithAnotherSource()
{
    QVERIFY(!m_addons->add(kHost, AddonAbility::Radio).isEmpty());
    transport().script(kRadio, songs({"Next"}));
    m_rows->load({.lastPlayed = song(QStringLiteral("Last")), .artists = {}, .songs = {song(QStringLiteral("A"))}});
    QTRY_COMPARE(m_rows->rows().size(), 1);
    QCOMPARE(transport().waitingCount(kRadio), 1);

    m_rows->clear();
    QVERIFY(m_rows->rows().isEmpty());
    // The answer it was still waiting for comes too late.
    QVERIFY(transport().answer(kRadio, songs({"New"})));
    QTest::qWait(20);
    QVERIFY(m_rows->mixes().isEmpty());
}

QTEST_GUILESS_MAIN(PersonalRowsTest)
#include "tst_personal_rows.moc"
