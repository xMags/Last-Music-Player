#include <QtTest/QtTest>

#include <QColor>
#include <QImage>
#include <QPainter>

#include <algorithm>
#include <cmath>

#include "ui/images/PictureRim.h"
#include "ui/theme/PageLook.h"

using lmp::ui::PageLook;
using lmp::ui::pictureRimColour;

namespace {

constexpr QColor DarkPage(16, 16, 17);
constexpr QColor LightPage(255, 255, 255);

[[nodiscard]] double linear(double channel)
{
    return channel <= 0.04045 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
}

[[nodiscard]] double luminance(const QColor& colour)
{
    return 0.2126 * linear(colour.redF()) + 0.7152 * linear(colour.greenF()) + 0.0722 * linear(colour.blueF());
}

[[nodiscard]] double contrast(const QColor& one, const QColor& other)
{
    const auto [dark, light] = std::minmax({luminance(one), luminance(other)});
    return (light + 0.05) / (dark + 0.05);
}

} // namespace

class PageLookTest : public QObject {
    Q_OBJECT

private slots:
    void theRimIgnoresThePictureMiddle()
    {
        QImage picture(200, 200, QImage::Format_RGB32);
        picture.fill(QColor(30, 60, 160));
        QPainter(&picture).fillRect(40, 40, 120, 120, QColor(230, 30, 30));

        QCOMPARE(pictureRimColour(picture), QColor(30, 60, 160));
    }

    void withoutAPictureThereIsNoRim()
    {
        QVERIFY(!pictureRimColour({}).isValid());

        QImage clear(20, 20, QImage::Format_ARGB32);
        clear.fill(Qt::transparent);
        QVERIFY(!pictureRimColour(clear).isValid());
    }

    void wordsAreEasyToReadOnEveryCover_data()
    {
        QTest::addColumn<QColor>("cover");
        QTest::newRow("black") << QColor(0, 0, 0);
        QTest::newRow("white") << QColor(255, 255, 255);
        QTest::newRow("grey") << QColor(120, 120, 120);
        QTest::newRow("red") << QColor(220, 20, 30);
        QTest::newRow("yellow") << QColor(250, 220, 40);
        QTest::newRow("blue") << QColor(10, 30, 200);
    }

    void wordsAreEasyToReadOnEveryCover()
    {
        QFETCH(const QColor, cover);
        for (const bool isDark : {true, false}) {
            const PageLook look = PageLook::of(cover, isDark ? DarkPage : LightPage, isDark);
            QVERIFY(contrast(look.quiet, look.ground) >= 4.5);
            QVERIFY(contrast(look.text, look.ground) >= contrast(look.quiet, look.ground));
        }
    }

    void theTintIsOnlyAHint()
    {
        for (const QColor& cover : {QColor(220, 20, 30), QColor(250, 220, 40), QColor(10, 30, 200)}) {
            QVERIFY(luminance(PageLook::of(cover, DarkPage, true).ground) < 0.03);
            QVERIFY(luminance(PageLook::of(cover, LightPage, false).ground) > 0.85);
            QVERIFY(PageLook::of(cover, DarkPage, true).ground != DarkPage);
        }
    }

    void withoutAColourThePageStaysAsItIs()
    {
        QCOMPARE(PageLook::of({}, DarkPage, true).ground, DarkPage);
        QCOMPARE(PageLook::of(Qt::transparent, LightPage, false).ground, LightPage);
        QVERIFY(!PageLook::of({}, DarkPage, true).hasDarkPicture);
    }

    void theWindowButtonsFollowThePicture()
    {
        QVERIFY(PageLook::of(QColor(20, 30, 60), LightPage, false).hasDarkPicture);
        QVERIFY(!PageLook::of(QColor(240, 235, 220), DarkPage, true).hasDarkPicture);
    }
};

QTEST_GUILESS_MAIN(PageLookTest)
#include "tst_page_look.moc"
