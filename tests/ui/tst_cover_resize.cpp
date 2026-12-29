#include <QImage>
#include <QObject>
#include <QTest>

#include <cmath>
#include <cstdlib>

#include "ui/images/CoverResize.h"

using lmp::ui::CoverSharpening;
using lmp::ui::shrinkCover;

namespace {

// A cover-like picture with fine detail: thin diagonal lines over a gradient.
QImage detailedPicture(int side)
{
    QImage image(side, side, QImage::Format_RGB32);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const int line = ((x + y) / 3) % 2 == 0 ? 90 : 0;
            image.setPixel(x, y, qRgb((x * 255 / side + line) % 256, (y * 255 / side) % 256, (128 + line) % 256));
        }
    }
    return image;
}

// Mean absolute luma difference between neighbouring pixels: how much fine
// detail a picture keeps.
double edgeEnergy(const QImage& picture)
{
    const QImage image = picture.convertToFormat(QImage::Format_RGB32);
    double total = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 1; x < image.width(); ++x) {
            total += std::abs(qGray(image.pixel(x, y)) - qGray(image.pixel(x - 1, y)));
        }
    }
    return total / (double(image.width() - 1) * image.height());
}

} // namespace

class CoverResizeTest : public QObject {
    Q_OBJECT

private slots:
    void coversTheFitKeepingTheShape();
    void neverEnlargesOrTouchesAPictureAtItsSize();
    void keepsFlatColourExact();
    void keepsTransparency();
    void matchesFullImageFilteringAcrossRowBoundaries();
    void keepsMoreDetailThanAreaAveraging();
    void sharpeningCanBeTurnedOff();
};

void CoverResizeTest::coversTheFitKeepingTheShape()
{
    const QImage wide = detailedPicture(800).scaled(800, 400);
    QCOMPARE(shrinkCover(wide, QSize(100, 100)).size(), QSize(200, 100));
    QCOMPARE(shrinkCover(detailedPicture(1200), QSize(275, 275)).size(), QSize(275, 275));
    QCOMPARE(shrinkCover(detailedPicture(1200), QSize(275, 275)).format(), QImage::Format_ARGB32_Premultiplied);
}

void CoverResizeTest::neverEnlargesOrTouchesAPictureAtItsSize()
{
    const QImage picture = detailedPicture(300);
    QCOMPARE(shrinkCover(picture, QSize(600, 600)), picture);
    QCOMPARE(shrinkCover(picture, QSize(300, 300)), picture);
    QCOMPARE(shrinkCover(picture, QSize()), picture);
    QCOMPARE(shrinkCover(picture, QSize(0, 10)), picture);
    QVERIFY(shrinkCover(QImage(), QSize(10, 10)).isNull());
}

void CoverResizeTest::keepsFlatColourExact()
{
    // Normalised weights and a thresholded mask: a flat picture stays flat,
    // edges included.
    QImage flat(640, 480, QImage::Format_RGB32);
    flat.fill(qRgb(37, 141, 222));
    const QImage reduced = shrinkCover(flat, QSize(97, 61));
    for (int y = 0; y < reduced.height(); ++y) {
        for (int x = 0; x < reduced.width(); ++x) {
            QCOMPARE(reduced.pixel(x, y), qRgb(37, 141, 222));
        }
    }
}

void CoverResizeTest::keepsTransparency()
{
    // Opaque left half, transparent right half: no colour bleeds into the
    // transparent side, and colour never exceeds alpha.
    QImage picture(400, 400, QImage::Format_ARGB32);
    picture.fill(Qt::transparent);
    for (int y = 0; y < 400; ++y) {
        for (int x = 0; x < 200; ++x) {
            picture.setPixel(x, y, qRgba(250, 20, 20, 255));
        }
    }
    const QImage reduced = shrinkCover(picture, QSize(100, 100));
    QCOMPARE(qAlpha(reduced.pixel(5, 50)), 255);
    QCOMPARE(qAlpha(reduced.pixel(95, 50)), 0);
    for (int y = 0; y < reduced.height(); ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(reduced.constScanLine(y));
        for (int x = 0; x < reduced.width(); ++x) {
            const int alpha = qAlpha(row[x]);
            QVERIFY(qRed(row[x]) <= alpha && qGreen(row[x]) <= alpha && qBlue(row[x]) <= alpha);
        }
    }
}

void CoverResizeTest::matchesFullImageFilteringAcrossRowBoundaries()
{
    // Different patterns in each channel expose swapped colours and stale rows.
    QImage picture(35, 119, QImage::Format_ARGB32);
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            picture.setPixel(x, y, qRgba((x * 9 + y * 7) % 256, (y * 5 + x * 3) % 256,
                                         (x * 11 + y * 13) % 256, (x * 13 + y * 3) % 256));
        }
    }

    // Reference pixels from the original full-image passes, including both
    // edges and the points where the seven-row blur buffer wraps.
    const QImage tall = shrinkCover(picture, QSize(5, 5));
    QCOMPARE(tall.size(), QSize(5, 17));
    QCOMPARE(tall.pixel(1, 0), 0x96411a71U);
    QCOMPARE(tall.pixel(0, 6), 0xc249c254U);
    QCOMPARE(tall.pixel(3, 7), 0xbf2745b3U);
    QCOMPARE(tall.pixel(2, 8), 0x9a153c8fU);
    QCOMPARE(tall.pixel(4, 14), 0xc8c14a5dU);
    QCOMPARE(tall.pixel(2, 16), 0x38300c14U);

    // Fewer rows than the filter uses, so the first and last repeat.
    const QImage small = shrinkCover(picture, QSize(1, 1));
    QCOMPARE(small.size(), QSize(1, 3));
    QCOMPARE(small.pixel(0, 0), 0x84464743U);
    QCOMPARE(small.pixel(0, 1), 0x7e3d3f3eU);
    QCOMPARE(small.pixel(0, 2), 0x7f403940U);
}

void CoverResizeTest::keepsMoreDetailThanAreaAveraging()
{
    // The reason for the function: at a tile's size at 125% it keeps
    // clearly more fine detail than Qt's smooth (area averaging) reduction.
    // The lines repeat every 24 pixels, about 5.5 after the reduction, so
    // they can still be shown; finer ones cannot, and area averaging turns
    // those into moire, which would score as "detail" here.
    QImage picture(1200, 1200, QImage::Format_RGB32);
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            const int level = (x / 12) % 2 == 0 ? 200 : 60;
            picture.setPixel(x, y, qRgb(level, level, level));
        }
    }
    const QSize fit(275, 275);
    const double ours = edgeEnergy(shrinkCover(picture, fit));
    const double areaAverage = edgeEnergy(picture.scaled(fit, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    QVERIFY2(ours > areaAverage * 1.05, qPrintable(QStringLiteral("%1 vs %2").arg(ours).arg(areaAverage)));
}

void CoverResizeTest::sharpeningCanBeTurnedOff()
{
    const QImage picture = detailedPicture(1200);
    const QSize fit(275, 275);
    const double plain = edgeEnergy(shrinkCover(picture, fit, CoverSharpening{.amount = 0.0}));
    const double sharpened = edgeEnergy(shrinkCover(picture, fit));
    QVERIFY2(sharpened > plain, qPrintable(QStringLiteral("%1 vs %2").arg(sharpened).arg(plain)));
}

QTEST_GUILESS_MAIN(CoverResizeTest)
#include "tst_cover_resize.moc"
