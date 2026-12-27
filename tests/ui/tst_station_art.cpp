#include <QDir>
#include <QImage>
#include <QSet>
#include <QTest>

#include <utility>

#include "core/addon/AddonSongIdentity.h"
#include "core/stations/StationSound.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/images/RadioArt.h"
#include "ui/images/StationLogo.h"
#include "ui/player/AmbientAccentSampler.h"
#include "ui/player/CoverSource.h"

using lmp::core::Track;
using lmp::core::stations::Sound;
using lmp::ui::CoverSource;
using lmp::ui::PlaceholderArtImageProvider;
using lmp::ui::RadioLook;

namespace {

constexpr int kSide = 64;

[[nodiscard]] Track station(const QString& name, const QString& line = QStringLiteral("India"))
{
    Track track;
    track.title = name;
    track.artist = line;
    track.sourceKind = QStringLiteral("remote");
    track.origin = lmp::core::addon::AddonOrigin;
    track.sourceUrl = lmp::core::addon::addonSongSourceUrl(
        {QStringLiteral("one.example.test"), name, lmp::core::addon::AddonSongKind::Station});
    return track;
}

[[nodiscard]] QImage draw(const QString& id)
{
    PlaceholderArtImageProvider provider;
    QSize size;
    return provider.requestImage(id, &size, QSize(kSide, kSide));
}

[[nodiscard]] QImage filled(int width, int height, const QColor& colour)
{
    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    image.fill(colour);
    return image;
}

// A see-through picture with a block of `colour` in the middle.
[[nodiscard]] QImage cutOut(const QColor& colour)
{
    QImage image = filled(300, 300, Qt::transparent);
    for (int y = 100; y < 200; ++y) {
        for (int x = 100; x < 200; ++x) {
            image.setPixelColor(x, y, colour);
        }
    }
    return image;
}

} // namespace

// The drawn radios of stations without a good logo, and what a good logo is.
class StationArtTest : public QObject {
    Q_OBJECT

private slots:
    void everyPackedRadioIsKnownAndDrawn();
    void everySoundHasARadio();
    void aStationKeepsItsLook();
    void stationsShareRadiosInOtherColours();
    void aStationsIdNamesItsLook();
    void idsOfOtherThingsNameNoLook();
    void unknownRadiosGiveNothing();
    void logosAreCheckedBeforeTheyShow();
    void seeThroughLogosGetAGround();
    void logosFitTheTile();
};

void StationArtTest::everyPackedRadioIsKnownAndDrawn()
{
    if (!QDir(QStringLiteral(":/placeholderart/radios")).exists()) {
        QSKIP("This build has no finished artwork.");
    }

    QStringList packed;
    for (const QString& file : QDir(QStringLiteral(":/placeholderart/radios")).entryList()) {
        packed.append(file.chopped(QStringLiteral(".webp").size()));
    }
    QStringList known = lmp::ui::radioNames();
    packed.sort();
    known.sort();
    QCOMPARE(known, packed);

    for (const QString& radio : std::as_const(known)) {
        const QImage alone = draw(QStringLiteral("radio/") + radio);
        QVERIFY2(!alone.isNull(), qPrintable(radio));
        QCOMPARE(alone.pixelColor(0, 0).alpha(), 0);
    }

    QList<QImage> seen;
    for (int colours = 0; colours < lmp::ui::radioColourCount(); ++colours) {
        const QImage cover = draw(lmp::ui::radioPictureId({known.first(), colours}));
        QCOMPARE(cover.size(), QSize(kSide, kSide));
        QCOMPARE(cover.pixelColor(0, 0).alpha(), 255);
        QVERIFY(!seen.contains(cover));
        seen.append(cover);
    }
}

void StationArtTest::everySoundHasARadio()
{
    QSet<QString> radios;
    for (const Sound sound : lmp::core::stations::allSounds()) {
        const RadioLook look = lmp::ui::radioLookOf(sound);
        QVERIFY(lmp::ui::radioNames().contains(look.radio));
        QVERIFY(lmp::ui::radioColoursOf(look).edge.isValid());
        radios.insert(look.radio);
    }
    QVERIFY(!radios.contains(lmp::ui::radioLookOf(Sound::Unknown).radio));
}

void StationArtTest::aStationKeepsItsLook()
{
    Track direct = station(QStringLiteral("Radio Mirchi 98.3"));
    Track elsewhere = station(QStringLiteral("Radio Mirchi 98.3"));
    elsewhere.sourceUrl = lmp::core::addon::addonSongSourceUrl(
        {QStringLiteral("two.example.test"), QStringLiteral("x"), lmp::core::addon::AddonSongKind::Station});
    QCOMPARE(lmp::ui::radioLookOf(direct), lmp::ui::radioLookOf(elsewhere));
}

void StationArtTest::stationsShareRadiosInOtherColours()
{
    QSet<QString> looks;
    QSet<QString> radios;
    for (int number = 0; number < 1000; ++number) {
        const RadioLook look = lmp::ui::radioLookOf(station(QStringLiteral("Station %1").arg(number)));
        looks.insert(lmp::ui::radioPictureId(look));
        radios.insert(look.radio);
    }
    // Six radios for stations that say nothing, each in every pair of colours.
    QCOMPARE(radios.size(), 6);
    QCOMPARE(looks.size(), 6 * lmp::ui::radioColourCount());
}

void StationArtTest::aStationsIdNamesItsLook()
{
    const Track track = station(QStringLiteral("Smooth Jazz"), QStringLiteral("Jazz"));
    const QString id = CoverSource::placeholderIdFor(track);
    const RadioLook look = lmp::ui::radioLookOf(track);
    QCOMPARE(lmp::ui::radioLookIn(id), std::optional(look));
    QCOMPARE(PlaceholderArtImageProvider::sourceFor(id, false),
             QStringLiteral("image://placeholder/") + lmp::ui::radioPictureId(look));

    const QColor middle = lmp::ui::radioColoursOf(look).middle;
    const lmp::core::AccentRgb accent = lmp::ui::AmbientAccentSampler::placeholderAccent(id);
    QCOMPARE(QColor(accent.red, accent.green, accent.blue), middle);
}

void StationArtTest::idsOfOtherThingsNameNoLook()
{
    for (const char* id : {"", "a", "radios", "radios/jazz", "radios/no-such/1", "radios/jazz/99", "radios/jazz/-1",
                           "radios/jazz/x", "covers/jazz/1"}) {
        QVERIFY2(!lmp::ui::radioLookIn(QString::fromLatin1(id)), id);
    }
}

void StationArtTest::unknownRadiosGiveNothing()
{
    for (const char* id : {"radio/no-such", "radio/", "radio/../covers/cat", "radios/no-such/1"}) {
        QVERIFY2(draw(QString::fromLatin1(id)).isNull(), id);
    }
}

void StationArtTest::logosAreCheckedBeforeTheyShow()
{
    const QSize fit(100, 100);
    QVERIFY(!lmp::ui::stationLogo(filled(300, 300, Qt::red), fit).isNull());
    QVERIFY(!lmp::ui::stationLogo(filled(300, 260, Qt::red), fit).isNull());
    QVERIFY(lmp::ui::stationLogo(filled(96, 96, Qt::red), fit).isNull());
    QVERIFY(lmp::ui::stationLogo(filled(600, 200, Qt::red), fit).isNull());
    QVERIFY(lmp::ui::stationLogo({}, fit).isNull());
}

void StationArtTest::seeThroughLogosGetAGround()
{
    const QImage dark = lmp::ui::stationLogo(cutOut(Qt::darkBlue), {});
    QCOMPARE(dark.width(), dark.height());
    QCOMPARE(dark.pixelColor(0, 0), QColor(Qt::white));
    QCOMPARE(dark.pixelColor(dark.width() / 2, dark.height() / 2), QColor(Qt::darkBlue));

    // White on white would show nothing.
    const QImage white = lmp::ui::stationLogo(cutOut(Qt::white), {});
    QVERIFY(white.pixelColor(0, 0).lightness() < 60);
}

void StationArtTest::logosFitTheTile()
{
    QCOMPARE(lmp::ui::stationLogo(filled(400, 400, Qt::red), QSize(120, 120)).size(), QSize(120, 120));
    // Nearly square: the rest is its own colour, not a cut through it.
    const QImage wide = lmp::ui::stationLogo(filled(360, 320, Qt::red), QSize(120, 120));
    QCOMPARE(wide.size(), QSize(120, 120));
    QCOMPARE(wide.pixelColor(60, 0), QColor(Qt::red));
}

QTEST_MAIN(StationArtTest)
#include "tst_station_art.moc"
