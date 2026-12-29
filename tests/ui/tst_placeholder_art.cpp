#include <QColor>
#include <QDir>
#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>

#include <cstdlib>
#include <utility>

#include "core/library/HomeMixBuilder.h"
#include "ui/images/ArtworkList.h"
#include "ui/images/CountryPictures.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/library/SystemPlaylists.h"
#include "ui/theme/ThemePalette.h"

using lmp::core::catalog::ChartKind;
using lmp::ui::ArtworkList;
using lmp::ui::PlaceholderArtImageProvider;
using ChartPlace = PlaceholderArtImageProvider::ChartPlace;

namespace {

constexpr int kSide = 64;
// White words on this grey, or a darker one, have a contrast of 4.5 to 1.
constexpr int kDarkEnoughForWhite = 118;

[[nodiscard]] QImage draw(const QString& id, const QSize& wanted = QSize(kSide, kSide))
{
    PlaceholderArtImageProvider provider;
    QSize size;
    return provider.requestImage(id, &size, wanted);
}

[[nodiscard]] bool isOpaque(const QImage& image)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(image.pixel(x, y)) != 255) {
                return false;
            }
        }
    }
    return true;
}

// How far apart two pictures of one size are, in brightness levels of 256.
[[nodiscard]] double meanDifference(const QImage& first, const QImage& second)
{
    qint64 sum = 0;
    for (int y = 0; y < first.height(); ++y) {
        for (int x = 0; x < first.width(); ++x) {
            sum += std::abs(qGray(first.pixel(x, y)) - qGray(second.pixel(x, y)));
        }
    }
    return static_cast<double>(sum) / (first.width() * first.height());
}

// The names of the pictures packed in a folder below ":/placeholderart", in order.
[[nodiscard]] QStringList packedIn(const QString& folder, const QString& ending)
{
    QStringList names;
    for (const QString& file : QDir(QStringLiteral(":/placeholderart/") + folder).entryList()) {
        names.append(file.chopped(ending.size()));
    }
    names.sort();
    return names;
}

// The names of the pictures that the countries use.
[[nodiscard]] QStringList ownCountryPictures()
{
    const QString folder = QStringLiteral("countries/");
    QStringList names;
    for (const QString& code : lmp::ui::countriesWithPicture()) {
        const QString picture = lmp::ui::countryPicture(code);
        if (picture.startsWith(folder)) {
            names.append(picture.sliced(folder.size()));
        }
    }
    return names;
}

// The finished artwork is not part of the repository, so a build may lack it.
[[nodiscard]] bool hasFinishedArtwork()
{
    return QDir(QStringLiteral(":/placeholderart/artists")).exists();
}

[[nodiscard]] QStringList sorted(QStringList names)
{
    names.sort();
    return names;
}

} // namespace

// The drawings that stand in for missing covers and artist photos.
class PlaceholderArtTest : public QObject {
    Q_OBJECT

private slots:
    void aBuildWithoutTheArtworkShowsFlatCovers()
    {
        if (hasFinishedArtwork()) {
            QSKIP("This build has the finished artwork.");
        }
        for (const char* id : {"artists/royal-crown", "genres/pop", "cities/mumbai", "mixes/daily-1", "objects/pop",
                               "raised-objects/pop", "spots/record-asleep", "radio/jazz", "radios/jazz/0"}) {
            const QImage image = draw(QString::fromLatin1(id));
            QVERIFY2(image.size() == QSize(kSide, kSide) && isOpaque(image), id);
        }
        QVERIFY(!draw(QStringLiteral("accents/listener/0097b2")).isNull());
    }

    void everyPictureFillsTheTileAndLooksDifferent()
    {
        if (!hasFinishedArtwork()) {
            QSKIP("This build has no finished artwork.");
        }
        QStringList ids;
        for (const QString& name : ArtworkList::shared().covers()) {
            ids.append(QStringLiteral("covers/") + name);
        }
        for (const QString& name : ArtworkList::shared().artists()) {
            ids.append(QStringLiteral("artists/") + name);
        }
        for (const QString& name : ArtworkList::shared().genreCovers()) {
            ids.append(QStringLiteral("genres/") + name);
        }
        for (const QString& name : ArtworkList::shared().objects()) {
            ids.append(QStringLiteral("objects/") + name);
            ids.append(QStringLiteral("raised-objects/") + name);
        }
        for (const QString& name : ArtworkList::shared().cities()) {
            ids.append(QStringLiteral("cities/") + name);
        }
        for (const QString& name : ArtworkList::shared().playlistCovers()) {
            ids.append(QStringLiteral("mixes/") + name);
        }
        for (const QString& name : ArtworkList::shared().accentLayers()) {
            ids.append(QStringLiteral("accents/%1/0097b2").arg(name));
        }
        ids.append({QStringLiteral("spots/record-asleep"), QStringLiteral("spots/every-playlist"),
                    QStringLiteral("spots/addon-plug"), QStringLiteral("spots/top-albums"),
                    QStringLiteral("spots/top-playlists")});

        QList<QImage> seen;
        for (const QString& id : std::as_const(ids)) {
            const QImage image = draw(id);
            QCOMPARE(image.size(), QSize(kSide, kSide));
            QVERIFY2(isOpaque(image), qPrintable(id));
            QVERIFY2(!seen.contains(image), qPrintable(id));
            seen.append(image);
        }
    }

    void everyPackedPictureIsUsedOnce()
    {
        if (!hasFinishedArtwork()) {
            QSKIP("This build has no finished artwork.");
        }
        const ArtworkList& list = ArtworkList::shared();
        QCOMPARE(sorted(list.covers()), packedIn(QStringLiteral("covers"), QStringLiteral(".svg")));
        QCOMPARE(sorted(list.artists()), packedIn(QStringLiteral("artists"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.genreCovers()), packedIn(QStringLiteral("genres"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.cities()), packedIn(QStringLiteral("cities"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.playlistCovers()), packedIn(QStringLiteral("mixes"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.spots()), packedIn(QStringLiteral("spots"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.accentLayers()), packedIn(QStringLiteral("accents"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.objects()), packedIn(QStringLiteral("objects"), QStringLiteral(".webp")));
        QCOMPARE(sorted(ownCountryPictures()), packedIn(QStringLiteral("countries"), QStringLiteral(".webp")));
        QCOMPARE(static_cast<std::size_t>(list.covers().size()) % lmp::ui::kArtworkGradientCount, std::size_t{0});
    }

    // The drawings that these replaced must not come back beside them.
    void nothingElseIsPacked()
    {
        if (!hasFinishedArtwork()) {
            QSKIP("This build has no finished artwork.");
        }
        QCOMPARE(sorted(QDir(QStringLiteral(":/placeholderart")).entryList()),
                 QStringList({QStringLiteral("accents"), QStringLiteral("artists"), QStringLiteral("artwork.json"),
                              QStringLiteral("cities"), QStringLiteral("countries"), QStringLiteral("covers"),
                              QStringLiteral("genres"), QStringLiteral("mixes"), QStringLiteral("objects"),
                              QStringLiteral("radios"), QStringLiteral("spots"), QStringLiteral("tall-mixes")}));
        QVERIFY(!QDir(QStringLiteral(":/chartart")).exists());
    }

    void theSameIdAlwaysGetsTheSameDrawing()
    {
        // "a" hashes to 97: gradient 97 % 9 = 7, then 10 % 6 = 4 among its
        // covers and 10 % 30 = 10 among the artists.
        QCOMPARE(PlaceholderArtImageProvider::sourceFor(QStringLiteral("a"), false),
                 QStringLiteral("image://placeholder/covers/bridge"));
        QCOMPARE(PlaceholderArtImageProvider::sourceFor(QStringLiteral("a"), true),
                 QStringLiteral("image://placeholder/artists/royal-crown"));
        // The other clients' pick.
        QCOMPARE(ArtworkList::shared().coverFor(QStringLiteral("abc")), QStringLiteral("butterfly"));
    }

    // The other clients pick the same portraits, so these must never change.
    void anArtistLooksTheSameInEveryCatalogue()
    {
        const ArtworkList& list = ArtworkList::shared();
        QCOMPARE(list.artistFor(QStringLiteral("Arijit Singh")), QStringLiteral("royal-crown"));
        QCOMPARE(list.artistFor(QStringLiteral("Nocturne Band")), QStringLiteral("big-headphones"));
        QCOMPARE(list.artistFor(QStringLiteral("A.R. Rahman")), QStringLiteral("afro-hair"));
        QCOMPARE(list.artistFor(QStringLiteral("अरिजीत सिंह")), QStringLiteral("silk-saree"));
        for (const QString& name : {QStringLiteral("Simon & Garfunkel"), QStringLiteral("simon and garfunkel"),
                                    QStringLiteral("  Simon  &  Garfunkel "), QStringLiteral("artist:Simon & Garfunkel")}) {
            QCOMPARE(list.artistFor(name), QStringLiteral("quiff-hair"));
        }
        for (const QString& name : {QStringLiteral("Beyoncé"), QStringLiteral("BEYONCE")}) {
            QCOMPARE(list.artistFor(name), QStringLiteral("cowboy-hat"));
        }
    }

    void everyMixAndBuiltInPlaylistHasACover()
    {
        const QStringList& covers = ArtworkList::shared().playlistCovers();
        for (const QString& id : lmp::core::HomeMixBuilder::ids()) {
            QVERIFY2(covers.contains(lmp::core::HomeMixBuilder::blank(id).cover), qPrintable(id));
        }
        for (const lmp::ui::SystemPlaylist& playlist : lmp::ui::systemPlaylists()) {
            QVERIFY2(covers.contains(playlist.cover), qPrintable(playlist.key));
        }
        QCOMPARE(PlaceholderArtImageProvider::playlistSource(QStringLiteral("daily-1")),
                 QStringLiteral("image://placeholder/mixes/daily-1"));
    }

    void everyMixFillsATallCard()
    {
        const QSize tall(kSide, kSide * 4 / 3);
        QStringList covers;
        for (const QString& id : lmp::core::HomeMixBuilder::ids()) {
            covers.append(lmp::core::HomeMixBuilder::blank(id).cover);
        }
        // Those made for the listener (PersonalRows).
        covers.append({QStringLiteral("discovery-mix"), QStringLiteral("braid"), QStringLiteral("knot"),
                       QStringLiteral("rings"), QStringLiteral("twist")});
        if (hasFinishedArtwork()) {
            QCOMPARE(sorted(covers), packedIn(QStringLiteral("tall-mixes"), QStringLiteral(".webp")));
        }

        // No tall picture of this one is drawn, so a flat cover stands in, as for all of
        // them in a build without the artwork.
        covers.append(QStringLiteral("liked-songs"));
        for (const QString& cover : std::as_const(covers)) {
            const QString source = PlaceholderArtImageProvider::tallMixSource(cover);
            const QImage image = draw(source.sliced(QStringLiteral("image://placeholder/").size()), tall);
            QCOMPARE(image.size(), tall);
            QVERIFY2(isOpaque(image), qPrintable(cover));
            // Dark enough for white words.
            const QImage foot = image.copy(0, tall.height() * 4 / 5, tall.width(), tall.height() / 5);
            const QImage average = foot.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            QVERIFY2(qGray(average.pixel(0, 0)) < kDarkEnoughForWhite, qPrintable(cover));
        }
    }

    void everyCountryFillsItsCard()
    {
        if (!hasFinishedArtwork()) {
            QSKIP("This build has no finished artwork.");
        }
        const QStringList codes = lmp::ui::countriesWithPicture();
        QVERIFY(codes.contains(QStringLiteral("jp")));
        for (const QString& code : codes) {
            const QImage image = draw(QStringLiteral("countries/") + code);
            QCOMPARE(image.size(), QSize(kSide, kSide));
            QVERIFY2(isOpaque(image), qPrintable(code));
        }
    }

    // The sights reach high up, so a wide card loses more of the foot than of the top.
    void aWideCardCutsACountryMostlyAtTheFoot()
    {
        if (!hasFinishedArtwork()) {
            QSKIP("This build has no finished artwork.");
        }
        constexpr int kWideHeight = kSide / 2;
        constexpr int kCutAbove = (kSide - kWideHeight) / 10;
        const QString france = QStringLiteral("countries/fr");
        const QImage wide = draw(france, QSize(kSide, kWideHeight));
        QCOMPARE(wide.size(), QSize(kSide, kWideHeight));
        QCOMPARE(wide, draw(france).copy(0, kCutAbove, kSide, kWideHeight));
    }

    void aCountryWithoutAPictureShowsACity()
    {
        QCOMPARE(PlaceholderArtImageProvider::countrySource(QStringLiteral("jp")),
                 QStringLiteral("image://placeholder/countries/jp"));
        QCOMPARE(PlaceholderArtImageProvider::countrySource(QStringLiteral("aq")),
                 QStringLiteral("image://placeholder/cities/any-city"));
    }

    void aPictureTakesTheAccentColour()
    {
        const auto listenerIn = [](const QColor& accent) {
            const QString source = PlaceholderArtImageProvider::accentSource(QLatin1StringView("listener"), accent);
            const QString prefix = QStringLiteral("image://%1/").arg(PlaceholderArtImageProvider::ProviderId);
            return draw(source.sliced(prefix.size()));
        };
        const QImage red = listenerIn(QColor(200, 30, 30));
        const QImage blue = listenerIn(QColor(30, 30, 200));
        QVERIFY(red.pixelColor(kSide / 2, kSide / 2).red() > red.pixelColor(kSide / 2, kSide / 2).blue());
        QVERIFY(blue.pixelColor(kSide / 2, kSide / 2).blue() > blue.pixelColor(kSide / 2, kSide / 2).red());
        QVERIFY(draw(QStringLiteral("accents/listener/nocolour")).isNull());
        QVERIFY(draw(QStringLiteral("accents/nothing/0097b2")).isNull());
    }

    void aGenreIsKnownByItsWords_data()
    {
        QTest::addColumn<QString>("genre");
        QTest::addColumn<QString>("picture");

        QTest::newRow("its own cover") << QStringLiteral("Hip-Hop/Rap") << QStringLiteral("genres/hip-hop");
        QTest::newRow("a known one of two") << QStringLiteral("Lo-Fi & Chill") << QStringLiteral("genres/lo-fi");
        QTest::newRow("the first of two") << QStringLiteral("Dance & Pop") << QStringLiteral("genres/dance");
        QTest::newRow("a sign as a word") << QStringLiteral("R&B") << QStringLiteral("genres/r-and-b");
        QTest::newRow("an accent") << QStringLiteral("Reggaetón") << QStringLiteral("genres/latin");
        QTest::newRow("only an object") << QStringLiteral("Tamil") << QStringLiteral("objects/tamil");
        QTest::newRow("only an object, too") << QStringLiteral("Punjabi") << QStringLiteral("objects/punjabi");
        QTest::newRow("before a wider one") << QStringLiteral("Indian Pop") << QStringLiteral("objects/indian-pop");
        QTest::newRow("two known ones") << QStringLiteral("Country & Americana") << QStringLiteral("genres/country");
        QTest::newRow("a language") << QStringLiteral("Hindi") << QStringLiteral("genres/bollywood");
        QTest::newRow("part of a word") << QStringLiteral("Trapeze") << QStringLiteral("genres/unknown-genre");
        QTest::newRow("nothing") << QString() << QStringLiteral("genres/unknown-genre");
    }

    void aGenreIsKnownByItsWords()
    {
        QFETCH(const QString, genre);
        QFETCH(const QString, picture);
        QCOMPARE(PlaceholderArtImageProvider::genreSource(genre), QStringLiteral("image://placeholder/") + picture);
    }

    void aMoodAndADecadeHaveTheirObject_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("isDecade");
        QTest::addColumn<QString>("object");

        QTest::newRow("a mood") << QStringLiteral("Feel good") << false << QStringLiteral("feel-good");
        QTest::newRow("a mood by another word") << QStringLiteral("Energy boosters") << false << QStringLiteral("energize");
        QTest::newRow("a mood that is a genre") << QStringLiteral("Chill") << false << QStringLiteral("chill");
        QTest::newRow("part of a word") << QStringLiteral("Lovely") << false << QStringLiteral("any-name");
        QTest::newRow("a decade") << QStringLiteral("1980s") << true << QStringLiteral("arcade");
        QTest::newRow("two digits") << QStringLiteral("'70s hits") << true << QStringLiteral("lava-lamp");
        QTest::newRow("two digits after 2000") << QStringLiteral("10s") << true << QStringLiteral("smartphone");
        QTest::newRow("before the first one") << QStringLiteral("1920s") << true << QStringLiteral("any-name");
        QTest::newRow("no year") << QStringLiteral("Oldies") << true << QStringLiteral("any-name");
    }

    void aMoodAndADecadeHaveTheirObject()
    {
        QFETCH(const QString, name);
        QFETCH(const bool, isDecade);
        QFETCH(const QString, object);
        const ArtworkList& list = ArtworkList::shared();
        QCOMPARE(isDecade ? list.decadeObjectFor(name) : list.moodObjectFor(name), object);
        QVERIFY(list.objects().contains(object));
    }

    void aPodcastTopicHasItsObject()
    {
        const ArtworkList& list = ArtworkList::shared();
        QCOMPARE(list.topicObjectFor(QStringLiteral("true-crime")), QStringLiteral("magnifier"));
        QCOMPARE(list.topicObjectFor(QStringLiteral("knitting")), QStringLiteral("any-name"));
        for (const char* topic : {"news", "comedy", "history", "science", "technology", "business", "sport", "stories",
                                  "society", "health", "education", "arts", "music", "film-and-tv", "kids", "religion",
                                  "leisure"}) {
            const QString object = list.topicObjectFor(QString::fromLatin1(topic));
            QVERIFY2(object != QStringLiteral("any-name") && list.objects().contains(object), topic);
        }
    }

    // The rest of the tile has the plain colour, so the picture must start with it.
    void theGlowOfATileFadesIntoItsColour()
    {
        const ArtworkList& list = ArtworkList::shared();
        for (const QString& object : list.objects()) {
            for (const auto& [folder, size] :
                 {std::pair("tiles/", QSize(210, 104)), std::pair("narrow-tiles/", QSize(130, 104)),
                  std::pair("bands/", QSize(580, 168))}) {
                const QImage tile = draw(QString::fromLatin1(folder) + object, size);
                QCOMPARE(tile.size(), size);
                QVERIFY2(isOpaque(tile), qPrintable(object));
                QCOMPARE(tile.pixelColor(0, 0), list.coloursOf(object).edge);
            }
        }
    }

    void anObjectKeepsItsPlaceOnADenseScreen()
    {
        if (!hasFinishedArtwork()) {
            QSKIP("This build has no finished artwork.");
        }
        for (const auto& [id, size] : {std::pair("tiles/football", QSize(210, 104)),
                                       std::pair("bands/football", QSize(580, 168))}) {
            const QImage plain = draw(QString::fromLatin1(id), size);
            const QImage dense = draw(QString::fromLatin1(id), size * 5)
                                     .scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            QVERIFY2(meanDifference(plain, dense) < 3, id);
        }
    }

    void aCutOutHasNothingBehindIt()
    {
        const QImage object = draw(QStringLiteral("cut-outs/pop"));
        QCOMPARE(object.size(), QSize(kSide, kSide));
        QCOMPARE(object.pixelColor(0, 0).alpha(), 0);
        // Not even a drawing where the build has no artwork.
        QCOMPARE(object.pixelColor(kSide / 2, kSide / 2).alpha() > 0, hasFinishedArtwork());
    }

    void aChartWithoutAPictureGetsOne_data()
    {
        QTest::addColumn<ChartKind>("kind");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("onItsCard");
        QTest::addColumn<QString>("onItsPage");

        const auto city = [](const char* name, const QString& picture) {
            const QString source = QStringLiteral("cities/") + picture;
            QTest::newRow(name) << ChartKind::City << QString::fromUtf8(name) << source << source;
        };
        city("Mumbai", QStringLiteral("mumbai"));
        city("Bombay", QStringLiteral("mumbai"));
        city("NEW YORK CITY", QStringLiteral("new-york"));
        city("São Paulo", QStringLiteral("sao-paulo"));
        city("Québec City", QStringLiteral("quebec-city"));
        city("Washington D.C.", QStringLiteral("washington"));
        city("Rio", QStringLiteral("rio-de-janeiro"));
        city("Pune", QStringLiteral("pune"));
        city("København", QStringLiteral("copenhagen"));
        city("東京", QStringLiteral("tokyo"));
        city("뉴욕", QStringLiteral("new-york"));
        city("Санкт-Петербург", QStringLiteral("saint-petersburg"));
        city("الدار البيضاء", QStringLiteral("casablanca"));
        city("मुंबई", QStringLiteral("mumbai"));
        city("Atlantis", QStringLiteral("any-city"));
        QTest::newRow("the region") << ChartKind::Global << QStringLiteral("India") << QStringLiteral("cities/near-you")
                                    << QStringLiteral("cities/near-you");
        QTest::newRow("a genre") << ChartKind::Genre << QStringLiteral("Hip-Hop/Rap")
                                 << QStringLiteral("raised-objects/hip-hop") << QStringLiteral("objects/hip-hop");
        QTest::newRow("an unknown genre") << ChartKind::Genre << QStringLiteral("Fjordcore")
                                          << QStringLiteral("raised-objects/any-name") << QStringLiteral("objects/any-name");
    }

    void aChartWithoutAPictureGetsOne()
    {
        QFETCH(const ChartKind, kind);
        QFETCH(const QString, name);
        QFETCH(const QString, onItsCard);
        QFETCH(const QString, onItsPage);

        lmp::core::catalog::ChartDescriptor chart;
        chart.ref.kind = kind;
        chart.name = name;
        const QString provider = QStringLiteral("image://placeholder/");
        QCOMPARE(PlaceholderArtImageProvider::chartSource(chart, ChartPlace::Card), provider + onItsCard);
        QCOMPARE(PlaceholderArtImageProvider::chartSource(chart, ChartPlace::Page), provider + onItsPage);
    }

    void aRegionsChartShowsWhatItLists()
    {
        using lmp::core::catalog::ResourceType;
        const auto pictureOf = [](ResourceType listed) {
            lmp::core::catalog::ChartDescriptor chart;
            chart.ref.kind = ChartKind::Global;
            chart.ref.resourceType = listed;
            chart.name = QStringLiteral("India");
            return PlaceholderArtImageProvider::chartSource(chart, ChartPlace::Card);
        };
        QCOMPARE(pictureOf(ResourceType::Song), QStringLiteral("image://placeholder/cities/near-you"));
        QCOMPARE(pictureOf(ResourceType::Album), QStringLiteral("image://placeholder/spots/top-albums"));
        QCOMPARE(pictureOf(ResourceType::Playlist), QStringLiteral("image://placeholder/spots/top-playlists"));
    }

    void unknownPicturesGiveNothing()
    {
        for (const char* id : {"covers/no-such", "covers/../artwork", "covers/", "covers/cat/1", "cat", "no-such/1",
                               "artists/no-such", "artists/../covers/cat", "artists/", "royal-crown",
                               "genres/no-such", "genres/", "objects/no-such", "objects/",
                               "tall-mixes/no-such", "tall-mixes/", "raised-objects/no-such",
                               "cut-outs/no-such", "tiles/no-such", "narrow-tiles/", "bands/no-such",
                               "cities/no-such", "cities/", "countries/no-such", "countries/", ""}) {
            QVERIFY2(draw(QString::fromLatin1(id)).isNull(), id);
        }
    }
};

QTEST_MAIN(PlaceholderArtTest)
#include "tst_placeholder_art.moc"
