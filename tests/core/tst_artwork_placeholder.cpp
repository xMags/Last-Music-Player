#include <QObject>
#include <QString>
#include <QTest>

#include "core/model/ArtworkPlaceholder.h"

using lmp::core::ArtworkPlaceholder;

// The expected values were worked out by hand from the hash: start at 0, for
// each UTF-16 unit take hash * 31 + unit, keep the low 32 bits, and finally
// take the remainder by the number of gradients (9).
class ArtworkPlaceholderTest : public QObject {
    Q_OBJECT

private slots:
    void gradientIndexMatchesHandValues();
    void gradientIndexWrapsAtThirtyTwoBits();
    void gradientIndexHandlesEdgeCases();
    void drawingIndexMatchesHandValues();
};

void ArtworkPlaceholderTest::gradientIndexMatchesHandValues()
{
    // "a": 97; 97 % 9 = 7.
    QCOMPARE(ArtworkPlaceholder::gradientIndexForId(QStringLiteral("a"), 9), 7);
    // "ab": 97 * 31 + 98 = 3105; 3105 = 9 * 345, so 0.
    QCOMPARE(ArtworkPlaceholder::gradientIndexForId(QStringLiteral("ab"), 9), 0);
    // "track": 110621003; 110621003 % 9 = 5.
    QCOMPARE(ArtworkPlaceholder::gradientIndexForId(QStringLiteral("track"), 9), 5);
}

void ArtworkPlaceholderTest::gradientIndexWrapsAtThirtyTwoBits()
{
    // "Daft Punk" passes 2^31: hash 2585154423, % 9 = 3. A signed 32-bit hash
    // would give a negative number here.
    QCOMPARE(ArtworkPlaceholder::gradientIndexForId(QStringLiteral("Daft Punk"), 9), 3);
    // Twenty "x" wrap several times: hash 845403648, % 9 = 6.
    QCOMPARE(ArtworkPlaceholder::gradientIndexForId(QString(20, QLatin1Char('x')), 9), 6);
}

void ArtworkPlaceholderTest::gradientIndexHandlesEdgeCases()
{
    QCOMPARE(ArtworkPlaceholder::gradientIndexForId(QString(), 9), 0);
    QCOMPARE(ArtworkPlaceholder::gradientIndexForId(QStringLiteral("a"), 0), 0);
}

void ArtworkPlaceholderTest::drawingIndexMatchesHandValues()
{
    // "a": 97 / 9 = 10; 10 % 6 = 4 and 10 % 4 = 2.
    QCOMPARE(ArtworkPlaceholder::drawingIndexForId(QStringLiteral("a"), 9, 6), 4);
    QCOMPARE(ArtworkPlaceholder::drawingIndexForId(QStringLiteral("a"), 9, 4), 2);
    // "ab": 3105 / 9 = 345; 345 % 6 = 3 and 345 % 4 = 1.
    QCOMPARE(ArtworkPlaceholder::drawingIndexForId(QStringLiteral("ab"), 9, 6), 3);
    QCOMPARE(ArtworkPlaceholder::drawingIndexForId(QStringLiteral("ab"), 9, 4), 1);
    QCOMPARE(ArtworkPlaceholder::drawingIndexForId(QString(), 9, 6), 0);
    QCOMPARE(ArtworkPlaceholder::drawingIndexForId(QStringLiteral("a"), 0, 6), 0);
    QCOMPARE(ArtworkPlaceholder::drawingIndexForId(QStringLiteral("a"), 9, 0), 0);
}

QTEST_GUILESS_MAIN(ArtworkPlaceholderTest)
#include "tst_artwork_placeholder.moc"
