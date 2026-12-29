#include "core/lyrics/WordTiming.h"

#include <QChar>

#include <algorithm>
#include <cmath>

namespace lmp::core::lyrics {

namespace {

// How long a sung syllable takes, about.
constexpr double kSyllableMs = 420.0;
// What a word takes besides its syllables, in syllables.
constexpr double kWordShare = 0.35;
// The light is done this long before the next line begins.
constexpr qint64 kRestMs = 200;

constexpr qint64 kLeastWaitMs = 5000;
constexpr qint64 kLeastGuessedWaitMs = 8000;
// The last word stands for a moment before the wait begins.
constexpr qint64 kWaitDelayMs = 400;

[[nodiscard]] bool isWrittenWithoutSpaces(QChar letter)
{
    switch (letter.script()) {
    case QChar::Script_Han:
    case QChar::Script_Hiragana:
    case QChar::Script_Katakana:
    case QChar::Script_Thai:
    case QChar::Script_Lao:
    case QChar::Script_Khmer:
    case QChar::Script_Myanmar:
        return true;
    default:
        return false;
    }
}

// Whether a word that stands on its own begins with this letter.
[[nodiscard]] bool beginsWord(const QString& text, qsizetype index)
{
    const QChar letter = text.at(index);
    if (index == 0 || text.at(index - 1).isSpace()) {
        return true;
    }
    return isWrittenWithoutSpaces(letter) && !letter.isMark();
}

[[nodiscard]] bool isVowel(QChar letter)
{
    return QStringLiteral("aeiouy").contains(letter);
}

[[nodiscard]] int latinSyllables(const QString& letters)
{
    int syllables = 0;
    bool afterVowel = false;
    for (const QChar letter : letters) {
        const bool vowel = isVowel(letter);
        syllables += vowel && !afterVowel ? 1 : 0;
        afterVowel = vowel;
    }
    // The silent e of "time".
    const bool endsSilent =
        syllables > 1 && letters.endsWith(QLatin1Char('e')) && !isVowel(letters.at(letters.size() - 2));
    return endsSilent ? syllables - 1 : syllables;
}

[[nodiscard]] double syllablesOf(QStringView word)
{
    QString letters;
    bool latin = true;
    for (const QChar letter : word.toString().normalized(QString::NormalizationForm_D).toLower()) {
        if (letter.isLetter()) {
            letters.append(letter);
            latin = latin && letter.script() == QChar::Script_Latin;
        }
    }
    // Elsewhere about two letters make a syllable.
    const double syllables = latin ? latinSyllables(letters) : std::ceil(static_cast<double>(letters.size()) / 2.0);
    return std::max(1.0, syllables);
}

[[nodiscard]] double weightOf(const QString& text, const LyricWord& word)
{
    return syllablesOf(QStringView(text).sliced(word.from, word.length)) + kWordShare;
}

[[nodiscard]] double weightOf(const QString& text, const QList<LyricWord>& words)
{
    double weight = 0.0;
    for (const LyricWord& word : words) {
        weight += weightOf(text, word);
    }
    return weight;
}

// When the last word of a line ends.
[[nodiscard]] qint64 singingEnd(const QList<LyricLine>& lines, int index)
{
    const QList<LyricWord> words = wordTimes(lines, index);
    return words.isEmpty() ? lines.at(index).timeMs : words.constLast().endMs;
}

} // namespace

QList<LyricWord> splitWords(const QString& text)
{
    QList<LyricWord> words;
    for (qsizetype index = 0; index < text.size(); ++index) {
        if (text.at(index).isSpace()) {
            continue;
        }
        if (beginsWord(text, index)) {
            words.append(LyricWord{.from = index});
        }
        words.last().length = index + 1 - words.constLast().from;
    }
    return words;
}

QList<LyricWord> spreadWords(const QString& text, qint64 startMs, qint64 lengthMs)
{
    QList<LyricWord> words = splitWords(text);
    const double whole = weightOf(text, words);
    double sung = 0.0;
    const auto timeAt = [startMs, lengthMs, whole](double weight) {
        return startMs + std::llround(static_cast<double>(lengthMs) * weight / whole);
    };
    for (LyricWord& word : words) {
        word.startMs = timeAt(sung);
        sung += weightOf(text, word);
        word.endMs = timeAt(sung);
    }
    return words;
}

QList<LyricWord> wordTimes(const QList<LyricLine>& lines, int index)
{
    if (index < 0 || index >= lines.size()) {
        return {};
    }
    const LyricLine& line = lines.at(index);
    if (!line.words.isEmpty()) {
        return line.words;
    }
    qint64 lengthMs = std::llround(weightOf(line.text, splitWords(line.text)) * kSyllableMs);
    if (index + 1 < lines.size()) {
        lengthMs = std::clamp<qint64>(lines.at(index + 1).timeMs - line.timeMs - kRestMs, 0, lengthMs);
    }
    return spreadWords(line.text, line.timeMs, lengthMs);
}

QList<LyricWait> waitsBetween(const QList<LyricLine>& lines)
{
    QList<LyricWait> waits;
    qint64 quietFrom = 0;
    bool isGuess = false;
    for (int index = 0; index < lines.size(); ++index) {
        const LyricLine& line = lines.at(index);
        const bool isEmpty = line.text.trimmed().isEmpty();
        if (isEmpty) {
            // The first empty line after the singing says when it ended.
            quietFrom = isGuess ? line.timeMs : quietFrom;
            isGuess = false;
            continue;
        }
        if (line.timeMs - quietFrom >= (isGuess ? kLeastGuessedWaitMs : kLeastWaitMs)) {
            waits.append(LyricWait{.line = index, .startMs = quietFrom, .endMs = line.timeMs});
        }
        const qint64 endMs = singingEnd(lines, index);
        quietFrom = std::max(quietFrom, endMs + kWaitDelayMs);
        isGuess = line.words.isEmpty();
    }
    return waits;
}

} // namespace lmp::core::lyrics
