#include <QTest>

#include "core/home/HomeCategories.h"
#include "core/home/ServedHome.h"

namespace categories = lmp::core::home::categories;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::CountryArtists;
using lmp::core::catalog::PlaylistGroup;
using lmp::core::catalog::ResourceType;
using lmp::core::catalog::Shelf;
using lmp::core::home::MaxOwnRows;
using lmp::core::home::ServedHome;
using lmp::core::home::sortServedShelves;
using lmp::core::melometa::DailyLists;

namespace {

CatalogItem itemOf(ResourceType type, const QString& id)
{
    CatalogItem item;
    item.type = type;
    item.catalogId = id;
    item.title = QStringLiteral("Title ") + id;
    return item;
}

Shelf shelfOf(const QString& id, const QString& category, ResourceType type)
{
    Shelf shelf;
    shelf.id = id;
    shelf.title = QStringLiteral("SERVER ") + id;
    shelf.category = category;
    shelf.type = type;
    shelf.items = {itemOf(type, id + QStringLiteral("-1"))};
    return shelf;
}

QStringList idsOf(const QList<Shelf>& shelves)
{
    QStringList ids;
    for (const Shelf& shelf : shelves) {
        ids.append(shelf.id);
    }
    return ids;
}

} // namespace

// Which of the app's sections a server's rows fill.
class ServedHomeTest : public QObject {
    Q_OBJECT

private slots:
    void rowsWithoutACategoryStayAsTheyAre();
    void listsKeepTheAppsNames();
    void tilesOpenTheServersPlaylists();
    void countriesWithPagesFillTheirRow();
    void aCategoryIsTakenOnce();
    void theWrongKindOfListFillsNothing();
    void rowsOfAddonsAreFew();
};

void ServedHomeTest::rowsWithoutACategoryStayAsTheyAre()
{
    const QList<Shelf> shelves{shelfOf(QStringLiteral("top-songs"), {}, ResourceType::Song),
                               shelfOf(QStringLiteral("albums"), {}, ResourceType::Album)};
    const ServedHome home = sortServedShelves(shelves);
    QCOMPARE(idsOf(home.own), idsOf(shelves));
    QCOMPARE(home.own.first().title, QStringLiteral("SERVER top-songs"));
    QVERIFY(home.lists.topSongs.items.isEmpty());
    QVERIFY(home.listIds.isEmpty());
}

void ServedHomeTest::listsKeepTheAppsNames()
{
    Shelf topSongs = shelfOf(QStringLiteral("x-1"), categories::TopSongs, ResourceType::Song);
    topSongs.country = QStringLiteral("in");
    const ServedHome home =
        sortServedShelves({topSongs, shelfOf(QStringLiteral("x-2"), categories::NewReleases, ResourceType::Album),
                           shelfOf(QStringLiteral("x-3"), categories::Podcasts, ResourceType::Playlist),
                           shelfOf(QStringLiteral("x-4"), categories::NewSongs, ResourceType::Song),
                           shelfOf(QStringLiteral("x-5"), categories::BiggestHits, ResourceType::Playlist),
                           shelfOf(QStringLiteral("x-6"), categories::GenreCharts, ResourceType::Playlist)});
    QCOMPARE(home.lists.topSongs.title, QStringLiteral("Top songs"));
    QCOMPARE(home.lists.topSongs.items.size(), 1);
    QCOMPARE(home.lists.topSongs.country, QStringLiteral("in"));
    QCOMPARE(home.lists.newReleases.title, QStringLiteral("New Albums"));
    QCOMPARE(home.lists.newSongs.title, QStringLiteral("New Songs"));
    QCOMPARE(home.lists.newSongs.items.size(), 1);
    QCOMPARE(home.lists.biggestHits.items.size(), 1);
    QCOMPARE(home.lists.genreCharts.items.size(), 1);
    QCOMPARE(home.listIds.value(DailyLists::TopSongs), QStringLiteral("x-1"));
    QCOMPARE(home.broadcasts.size(), 1);
    QCOMPARE(home.broadcasts.first().title, QStringLiteral("Podcasts"));
    QVERIFY(home.own.isEmpty() && home.others.isEmpty());
}

void ServedHomeTest::tilesOpenTheServersPlaylists()
{
    Shelf countries = shelfOf(QStringLiteral("x-1"), categories::Countries, ResourceType::Playlist);
    countries.items.first().countryCode = QStringLiteral("in");
    countries.items.append(itemOf(ResourceType::Playlist, QStringLiteral("nowhere")));
    const ServedHome home =
        sortServedShelves({countries, shelfOf(QStringLiteral("x-2"), categories::Genres, ResourceType::Playlist)});
    QCOMPARE(home.lists.countries.size(), 1);
    QCOMPARE(home.lists.countries.first().code, QStringLiteral("in"));
    QCOMPARE(home.lists.countries.first().playlistId, QStringLiteral("x-1-1"));
    QCOMPARE(idsOf(home.lists.genres), QStringList{QStringLiteral("x-2-1")});

    // One with playlists behind it is told apart.
    Shelf moods = shelfOf(QStringLiteral("x-3"), categories::Moods, ResourceType::Playlist);
    moods.items.first().leadsTo = PlaylistGroup::Mood;
    Shelf decades = shelfOf(QStringLiteral("x-4"), categories::Decades, ResourceType::Playlist);
    decades.items.first().leadsTo = PlaylistGroup::Decade;
    const ServedHome groups = sortServedShelves({moods, decades});
    QCOMPARE(idsOf(groups.lists.moods), QStringList{QStringLiteral("served-mood:x-3-1")});
    QCOMPARE(idsOf(groups.lists.decades), QStringList{QStringLiteral("served-decade:x-4-1")});
}

void ServedHomeTest::countriesWithPagesFillTheirRow()
{
    const QList<CountryArtists> withPages{
        {.code = QStringLiteral("br"), .artists = {itemOf(ResourceType::Artist, QStringLiteral("a"))}}};
    const ServedHome home = sortServedShelves({}, withPages);
    QCOMPARE(home.lists.countries.size(), 1);
    QCOMPARE(home.lists.countries.first().code, QStringLiteral("br"));
    QCOMPARE(home.lists.countries.first().artists.size(), 1);
    QVERIFY(home.lists.countries.first().playlistId.isEmpty());

    // Those with a playlist have the row to themselves.
    Shelf playlists = shelfOf(QStringLiteral("x-1"), categories::Countries, ResourceType::Playlist);
    playlists.items.first().countryCode = QStringLiteral("in");
    const ServedHome both = sortServedShelves({playlists}, withPages);
    QCOMPARE(both.lists.countries.size(), 1);
    QCOMPARE(both.lists.countries.first().code, QStringLiteral("in"));
}

void ServedHomeTest::aCategoryIsTakenOnce()
{
    const ServedHome home =
        sortServedShelves({shelfOf(QStringLiteral("x-1"), categories::Moods, ResourceType::Playlist),
                           shelfOf(QStringLiteral("x-2"), categories::Moods, ResourceType::Playlist)});
    QCOMPARE(idsOf(home.lists.moods), QStringList{QStringLiteral("x-1-1")});
    QVERIFY(home.others.isEmpty());
}

void ServedHomeTest::theWrongKindOfListFillsNothing()
{
    const ServedHome home =
        sortServedShelves({shelfOf(QStringLiteral("x-1"), categories::TopSongs, ResourceType::Album),
                           shelfOf(QStringLiteral("x-2"), categories::Countries, ResourceType::Playlist),
                           shelfOf(QStringLiteral("x-3"), categories::TopSongs, ResourceType::Song)});
    QCOMPARE(home.listIds.value(DailyLists::TopSongs), QStringLiteral("x-3"));
    QVERIFY(home.lists.countries.isEmpty());
    QCOMPARE(idsOf(home.others), (QStringList{QStringLiteral("x-1"), QStringLiteral("x-2")}));
}

void ServedHomeTest::rowsOfAddonsAreFew()
{
    QList<Shelf> shelves;
    for (int number = 0; number < 3 * MaxOwnRows; ++number) {
        shelves.append(shelfOf(QStringLiteral("x-%1").arg(number), QStringLiteral("other"), ResourceType::Song));
        shelves.append(shelfOf(QStringLiteral("own-%1").arg(number), {}, ResourceType::Song));
    }
    const ServedHome home = sortServedShelves(shelves);
    QCOMPARE(home.others.size(), MaxOwnRows);
    QCOMPARE(home.own.size(), 3 * MaxOwnRows);
}

QTEST_GUILESS_MAIN(ServedHomeTest)
#include "tst_served_home.moc"
