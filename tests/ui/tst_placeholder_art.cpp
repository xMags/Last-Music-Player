#include <QColor>
#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>

#include <cstdlib>

#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/theme/ThemePalette.h"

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

// Within one step a channel, which is what rounding may differ by.
[[nodiscard]] bool isNear(const QColor& actual, const QColor& expected)
{
    return std::abs(actual.red() - expected.red()) <= 1 && std::abs(actual.green() - expected.green()) <= 1
        && std::abs(actual.blue() - expected.blue()) <= 1;
}

} // namespace

// The drawings that stand in for missing covers and artist photos.
class PlaceholderArtTest : public QObject {
    Q_OBJECT

private slots:
    void everyDrawingFillsTheTileInEveryGradient()
    {
        const QStringList drawings =
            PlaceholderArtImageProvider::coverDrawings() + PlaceholderArtImageProvider::personDrawings();
        QList<QImage> seen;
        for (const QString& drawing : drawings) {
            for (std::size_t gradient = 0; gradient < lmp::ui::kArtworkGradientCount; ++gradient) {
                const QString id = QStringLiteral("%1/%2").arg(drawing).arg(gradient);
                const QByteArray svg = PlaceholderArtImageProvider::svgFor(drawing, static_cast<int>(gradient));
                QVERIFY2(!svg.isEmpty() && !svg.contains('{'), qPrintable(id));

                const QImage image = draw(id);
                QCOMPARE(image.size(), QSize(kSide, kSide));
                QVERIFY2(isOpaque(image), qPrintable(id));
                QVERIFY2(!seen.contains(image), qPrintable(id));
                seen.append(image);
            }
        }
    }

    void theSameIdAlwaysGetsTheSameDrawing()
    {
        // "a" hashes to 97: gradient 97 % 9 = 7, then 10 % 6 = 4 and 10 % 4 = 2.
        QCOMPARE(PlaceholderArtImageProvider::sourceFor(QStringLiteral("a"), false),
                 QStringLiteral("image://placeholder/bars/7"));
        QCOMPARE(PlaceholderArtImageProvider::sourceFor(QStringLiteral("a"), true),
                 QStringLiteral("image://placeholder/person-curls/7"));
    }

    void tonesMatchTheDesign()
    {
        // The record's label runs from the pale to the light tone, the
        // person's face from skin to its shade.
        const QByteArray record = PlaceholderArtImageProvider::svgFor(QStringLiteral("record"), 4);
        QVERIFY(isNear(stopColor(record, "paint2", 0), QColor(0xD1, 0xFA, 0xF6)));
        QVERIFY(isNear(stopColor(record, "paint2", 1), QColor(0x8B, 0xEE, 0xDC)));
        QVERIFY(isNear(stopColor(record, "paint1", 0), QColor(0x14, 0x6B, 0x39)));
        QVERIFY(isNear(stopColor(record, "paint1", 1), QColor(0x0C, 0x36, 0x19)));

        const QByteArray person = PlaceholderArtImageProvider::svgFor(QStringLiteral("person-short"), 4);
        QVERIFY(isNear(stopColor(person, "paint1", 0), QColor(0xEB, 0xEF, 0xE6)));
        QVERIFY(isNear(stopColor(person, "paint1", 1), QColor(0xB2, 0xCC, 0xB4)));
    }

    void unknownDrawingsAndGradientsGiveNothing()
    {
        for (const char* id : {"no-such/1", "../record/1", "record/9", "record/-1", "record/x", "record", ""}) {
            QVERIFY2(draw(QString::fromLatin1(id)).isNull(), id);
        }
    }

private:
    // The colour of one stop of the gradient with this id.
    [[nodiscard]] static QColor stopColor(const QByteArray& svg, const QByteArray& gradientId, int stop)
    {
        constexpr QByteArrayView Attribute{"stop-color=\""};
        qsizetype at = svg.indexOf("id=\"" + gradientId + '"');
        for (int index = 0; index <= stop; ++index) {
            at = svg.indexOf(Attribute, at) + Attribute.size();
        }
        return QColor(QLatin1StringView(svg.constData() + at, 7));
    }
};

QTEST_MAIN(PlaceholderArtTest)
#include "tst_placeholder_art.moc"
