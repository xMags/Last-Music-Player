#include "core/lyrics/LrcText.h"
#include "core/lyrics/WordTiming.h"

#include <QtTest/QtTest>

namespace lyrics = lmp::core::lyrics;

namespace {

[[nodiscard]] QStringList wordsIn(const lyrics::LyricLine& line)
{
    QStringList words;
    for (const lyrics::LyricWord& word : line.words) {
        words.append(line.text.sliced(word.from, word.length));
    }
    return words;
}

[[nodiscard]] lyrics::LyricLine line(qint64 timeMs, const QString& text)
{
    return {timeMs, text};
}

} // namespace

class WordTimingTest : public QObject {
    Q_OBJECT

private slots:
    void readsTheTimeOfEveryWord();
    void joinsTheSyllablesOfAWord();
    void leavesOtherAnglesInTheText();
    void repeatedLinesKeepNoWordTimes();
    void wordTimesRoundTrip();
    void splitsScriptsWithoutSpaces();
    void estimateFillsTheLineInOrder();
    void estimateEndsBeforeTheNextLine();
    void givenTimesAreKept();
    void waitsNeedALongQuiet();
    void anEmptyLineStartsAWait();
};

void WordTimingTest::readsTheTimeOfEveryWord()
{
    const QList<lyrics::LyricLine> lines =
        lyrics::parseLrc(QStringLiteral("[00:10.00]<00:10.00>paper <00:10.50>lanterns<00:11.20>\n"));
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines.at(0).text, QStringLiteral("paper lanterns"));
    QCOMPARE(wordsIn(lines.at(0)), QStringList({QStringLiteral("paper"), QStringLiteral("lanterns")}));
    QCOMPARE(lines.at(0).words.at(0).startMs, 10000);
    QCOMPARE(lines.at(0).words.at(0).endMs, 10500);
    QCOMPARE(lines.at(0).words.at(1).endMs, 11200);

    // Spaces on both sides of the tags stand once.
    QCOMPARE(lyrics::parseLrc(QStringLiteral("[00:01.00] <00:01.00> one <00:02.00> two <00:03.00>\n")).at(0).text,
             QStringLiteral("one two"));
}

void WordTimingTest::joinsTheSyllablesOfAWord()
{
    const lyrics::LyricLine read =
        lyrics::parseLrc(QStringLiteral("[00:01.00]<00:01.00>lan<00:01.30>terns <00:02.00>high<00:02.50>\n")).at(0);
    QCOMPARE(read.text, QStringLiteral("lanterns high"));
    QCOMPARE(wordsIn(read), QStringList({QStringLiteral("lanterns"), QStringLiteral("high")}));
    QCOMPARE(read.words.at(0).startMs, 1000);
    QCOMPARE(read.words.at(0).endMs, 2000);
}

void WordTimingTest::leavesOtherAnglesInTheText()
{
    const lyrics::LyricLine read = lyrics::parseLrc(QStringLiteral("[00:01.00]one <3 two <soft>\n")).at(0);
    QCOMPARE(read.text, QStringLiteral("one <3 two <soft>"));
    QVERIFY(read.words.isEmpty());
}

void WordTimingTest::repeatedLinesKeepNoWordTimes()
{
    const QList<lyrics::LyricLine> lines =
        lyrics::parseLrc(QStringLiteral("[00:01.00][00:09.00]<00:01.00>again<00:02.00>\n"));
    QCOMPARE(lines.size(), 2);
    QCOMPARE(lines.at(1).text, QStringLiteral("again"));
    QVERIFY(lines.at(0).words.isEmpty());
    QVERIFY(lines.at(1).words.isEmpty());
}

void WordTimingTest::wordTimesRoundTrip()
{
    const QString text =
        QStringLiteral("[00:10.00]<00:10.00>paper <00:10.50>lanterns<00:11.20> <00:12.00>high<00:12.90>\n");
    const QList<lyrics::LyricLine> lines = lyrics::parseLrc(text);
    QCOMPARE(lines.at(0).words.size(), 3);
    QCOMPARE(lines.at(0).words.at(1).endMs, 11200);
    QCOMPARE(lyrics::formatLrc(lines), text);
}

void WordTimingTest::splitsScriptsWithoutSpaces()
{
    QCOMPARE(lyrics::splitWords(QString::fromUtf8("\xE5\xA4\x9C\xE3\x81\xAE\xE6\xB5\xB7")).size(), 3);
    QCOMPARE(lyrics::splitWords(
                 QString::fromUtf8("\xE0\xA4\xB0\xE0\xA4\xBE\xE0\xA4\xA4 \xE0\xA4\x95\xE0\xA5\x80")).size(), 2);
    QVERIFY(lyrics::splitWords(QStringLiteral("  ")).isEmpty());
}

void WordTimingTest::estimateFillsTheLineInOrder()
{
    const QList<lyrics::LyricLine> lines{line(1000, QStringLiteral("a lantern")), line(60000, QStringLiteral("end"))};
    const QList<lyrics::LyricWord> words = lyrics::wordTimes(lines, 0);
    QCOMPARE(words.size(), 2);
    QCOMPARE(words.at(0).startMs, 1000);
    QCOMPARE(words.at(1).startMs, words.at(0).endMs);
    // The longer word takes longer, and a far next line does not stretch either.
    QVERIFY(words.at(1).endMs - words.at(1).startMs > words.at(0).endMs - words.at(0).startMs);
    QVERIFY(words.at(1).endMs < 4000);
}

void WordTimingTest::estimateEndsBeforeTheNextLine()
{
    const QList<lyrics::LyricLine> lines{line(1000, QStringLiteral("many words in a very short line")),
                                         line(2000, QStringLiteral("next")), line(2000, QStringLiteral("same time"))};
    QVERIFY(lyrics::wordTimes(lines, 0).constLast().endMs < 2000);
    // Two lines at one time leave the first no room, and no time runs backwards.
    QCOMPARE(lyrics::wordTimes(lines, 1).constLast().endMs, 2000);
    QVERIFY(lyrics::wordTimes(lines, 3).isEmpty());
    QVERIFY(lyrics::wordTimes(lines, -1).isEmpty());
}

void WordTimingTest::givenTimesAreKept()
{
    const QList<lyrics::LyricLine> lines =
        lyrics::parseLrc(QStringLiteral("[00:01.00]<00:01.00>slow <00:08.00>word<00:09.00>\n"));
    QCOMPARE(lyrics::wordTimes(lines, 0).at(1).startMs, 8000);
}

void WordTimingTest::waitsNeedALongQuiet()
{
    const QList<lyrics::LyricLine> lines{line(7000, QStringLiteral("one")), line(12000, QStringLiteral("two")),
                                         line(40000, QStringLiteral("three"))};
    const QList<lyrics::LyricWait> waits = lyrics::waitsBetween(lines);
    QCOMPARE(waits.size(), 2);
    QCOMPARE(waits.at(0).line, 0);
    QCOMPARE(waits.at(0).startMs, 0);
    QCOMPARE(waits.at(0).endMs, 7000);
    QCOMPARE(waits.at(1).line, 2);
    QVERIFY(waits.at(1).startMs > 12000);
    QVERIFY(lyrics::waitsBetween({}).isEmpty());
}

void WordTimingTest::anEmptyLineStartsAWait()
{
    const QList<lyrics::LyricLine> lines{line(1000, QStringLiteral("one")), line(9000, QString()),
                                         line(15000, QStringLiteral("two"))};
    const QList<lyrics::LyricWait> waits = lyrics::waitsBetween(lines);
    QCOMPARE(waits.size(), 1);
    QCOMPARE(waits.at(0).line, 2);
    QCOMPARE(waits.at(0).startMs, 9000);
}

QTEST_GUILESS_MAIN(WordTimingTest)
#include "tst_word_timing.moc"
