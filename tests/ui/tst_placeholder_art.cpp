#include <QDir>
#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>

#include <utility>

#include "ui/images/ArtworkList.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/theme/ThemePalette.h"

using lmp::ui::ArtworkList;
using lmp::ui::PlaceholderArtImageProvider;

namespace {

constexpr int kSide = 64;

[[nodiscard]] QImage draw(const QString& id)
{
    PlaceholderArtImageProvider provider;
    QSize size;
    return provider.requestImage(id, &size, QSize(kSide, kSide));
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
    void everyPictureFillsTheTileAndLooksDifferent()
    {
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
        }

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
        const ArtworkList& list = ArtworkList::shared();
        QCOMPARE(sorted(list.covers()), packedIn(QStringLiteral("covers"), QStringLiteral(".svg")));
        QCOMPARE(sorted(list.artists()), packedIn(QStringLiteral("artists"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.genreCovers()), packedIn(QStringLiteral("genres"), QStringLiteral(".webp")));
        QCOMPARE(sorted(list.objects()), packedIn(QStringLiteral("objects"), QStringLiteral(".webp")));
        QCOMPARE(static_cast<std::size_t>(list.covers().size()) % lmp::ui::kArtworkGradientCount, std::size_t{0});
    }

    // The drawings that these replaced must not come back beside them.
    void nothingElseIsPacked()
    {
        QCOMPARE(sorted(QDir(QStringLiteral(":/placeholderart")).entryList()),
                 QStringList({QStringLiteral("artists"), QStringLiteral("artwork.json"), QStringLiteral("covers"),
                              QStringLiteral("genres"), QStringLiteral("objects"), QStringLiteral("radios")}));
    }

    void theSameIdAlwaysGetsTheSameDrawing()
    {
        // "a" hashes to 97: gradient 97 % 9 = 7, then 10 % 6 = 4 among its
        // covers and 10 % 30 = 10 among the artists.
        QCOMPARE(PlaceholderArtImageProvider::sourceFor(QStringLiteral("a"), false),
                 QStringLiteral("image://placeholder/covers/bridge"));
        QCOMPARE(PlaceholderArtImageProvider::sourceFor(QStringLiteral("a"), true),
                 QStringLiteral("image://placeholder/artists/royal-crown"));
    }

    // The other clients pick the same portraits, so these must never change.
    void anArtistLooksTheSameInEveryCatalogue()
    {
        const ArtworkList& list = ArtworkList::shared();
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

    void aGenreIsKnownByItsWords_data()
    {
        QTest::addColumn<QString>("genre");
        QTest::addColumn<QString>("picture");

        QTest::newRow("its own cover") << QStringLiteral("Hip-Hop/Rap") << QStringLiteral("genres/hip-hop");
        QTest::newRow("the first of two") << QStringLiteral("Dance & Pop") << QStringLiteral("genres/dance");
        QTest::newRow("a sign as a word") << QStringLiteral("R&B") << QStringLiteral("genres/r-and-b");
        QTest::newRow("an accent") << QStringLiteral("Reggaetón") << QStringLiteral("genres/latin");
        QTest::newRow("only an object") << QStringLiteral("Tamil") << QStringLiteral("objects/tamil");
        QTest::newRow("before a wider one") << QStringLiteral("Indian Pop") << QStringLiteral("objects/indian-pop");
        QTest::newRow("part of a word") << QStringLiteral("Trapeze") << QStringLiteral("genres/unknown-genre");
        QTest::newRow("nothing") << QString() << QStringLiteral("genres/unknown-genre");
    }

    void aGenreIsKnownByItsWords()
    {
        QFETCH(const QString, genre);
        QFETCH(const QString, picture);
        QCOMPARE(PlaceholderArtImageProvider::genreSource(genre), QStringLiteral("image://placeholder/") + picture);
    }

    void unknownPicturesGiveNothing()
    {
        for (const char* id : {"covers/no-such", "covers/../artwork", "covers/", "covers/cat/1", "cat", "no-such/1",
                               "artists/no-such", "artists/../covers/cat", "artists/", "royal-crown",
                               "genres/no-such", "genres/", "objects/no-such", "objects/", ""}) {
            QVERIFY2(draw(QString::fromLatin1(id)).isNull(), id);
        }
    }
};

QTEST_MAIN(PlaceholderArtTest)
#include "tst_placeholder_art.moc"
