#include "core/lyrics/LrcText.h"

#include "core/lyrics/WordTiming.h"

#include <QChar>
#include <QStringList>
#include <QStringView>

#include <algorithm>
#include <optional>

namespace lmp::core::lyrics {

namespace {

// How long a line's last word is taken to last when no tag ends it.
constexpr qint64 kUnknownWordMs = 600;

// Reads "[m:ss]" up to "[mmm:ss.xxx]" at the start of `tag` (without its
// brackets); empty for any other tag.
[[nodiscard]] std::optional<qint64> timeTag(QStringView tag)
{
    const qsizetype colon = tag.indexOf(QLatin1Char(':'));
    if (colon < 1) {
        return std::nullopt;
    }
    bool minutesOk = false;
    const qint64 minutes = tag.first(colon).toLongLong(&minutesOk);
    if (!minutesOk || minutes < 0) {
        return std::nullopt;
    }
    QStringView rest = tag.sliced(colon + 1);
    // Seconds, then an optional fraction after "." or ":".
    qsizetype split = rest.indexOf(QLatin1Char('.'));
    if (split < 0) {
        split = rest.indexOf(QLatin1Char(':'));
    }
    const QStringView secondsText = split < 0 ? rest : rest.first(split);
    const QStringView fractionText = split < 0 ? QStringView() : rest.sliced(split + 1);
    if (secondsText.size() != 2 || fractionText.size() > 3) {
        return std::nullopt;
    }
    bool secondsOk = false;
    const qint64 seconds = secondsText.toLongLong(&secondsOk);
    if (!secondsOk || seconds < 0 || seconds > 59) {
        return std::nullopt;
    }
    qint64 fractionMs = 0;
    if (!fractionText.isEmpty()) {
        bool fractionOk = false;
        const qint64 fraction = fractionText.toLongLong(&fractionOk);
        if (!fractionOk || fraction < 0) {
            return std::nullopt;
        }
        // "5" is 500 ms, "05" is 50 ms, "005" is 5 ms.
        fractionMs = fractionText.size() == 1 ? fraction * 100 : fractionText.size() == 2 ? fraction * 10 : fraction;
    }
    return (minutes * 60 + seconds) * 1000 + fractionMs;
}

[[nodiscard]] QString twoDigits(qint64 value)
{
    return QString::number(value).rightJustified(2, QLatin1Char('0'));
}

[[nodiscard]] QString timeText(qint64 timeMs)
{
    const qint64 ms = std::max<qint64>(0, timeMs);
    return twoDigits(ms / 60000) + QLatin1Char(':') + twoDigits((ms / 1000) % 60) + QLatin1Char('.')
        + twoDigits((ms % 1000) / 10);
}

[[nodiscard]] QString wordTag(qint64 timeMs)
{
    return QLatin1Char('<') + timeText(timeMs) + QLatin1Char('>');
}

// The line's text with the time of every word before it, and after a word that a pause follows.
[[nodiscard]] QString timedWordsText(const LyricLine& line)
{
    QString text;
    for (qsizetype index = 0; index < line.words.size(); ++index) {
        const LyricWord& word = line.words.at(index);
        const bool isLast = index + 1 == line.words.size();
        const qsizetype end = word.from + word.length;
        text += wordTag(word.startMs) + line.text.sliced(word.from, word.length);
        if (isLast || line.words.at(index + 1).startMs != word.endMs) {
            text += wordTag(word.endMs);
        }
        if (!isLast) {
            text += line.text.sliced(end, line.words.at(index + 1).from - end);
        }
    }
    return text;
}

// A piece of a line between two word tags.
struct TimedPiece {
    std::optional<qint64> startMs;
    QString text;
};

[[nodiscard]] QList<TimedPiece> timedPieces(QStringView row)
{
    QList<TimedPiece> pieces{TimedPiece{}};
    while (!row.isEmpty()) {
        const qsizetype close = row.startsWith(QLatin1Char('<')) ? row.indexOf(QLatin1Char('>')) : -1;
        const std::optional<qint64> time = close > 0 ? timeTag(row.sliced(1, close - 1)) : std::nullopt;
        if (time) {
            pieces.append(TimedPiece{time, {}});
            row = row.sliced(close + 1);
            continue;
        }
        pieces.last().text.append(row.front());
        row = row.sliced(1);
    }
    return pieces;
}

// Adds a piece's words to the line. One that goes on where a word stopped, as the
// syllables of a word do, makes that word longer.
void addPiece(LyricLine& line, const QString& piece, qint64 startMs, qint64 endMs)
{
    const qsizetype offset = line.text.size();
    line.text += piece;
    QList<LyricWord> words = spreadWords(piece, startMs, std::max<qint64>(0, endMs - startMs));
    for (LyricWord& word : words) {
        word.from += offset;
    }
    const QList<LyricWord> whole = splitWords(line.text);
    const bool goesOn = !words.isEmpty() && !line.words.isEmpty()
        && std::none_of(whole.cbegin(), whole.cend(),
                        [&words](const LyricWord& word) { return word.from == words.constFirst().from; });
    if (goesOn) {
        const LyricWord rest = words.takeFirst();
        LyricWord& word = line.words.last();
        word.endMs = rest.endMs;
        word.length = rest.from + rest.length - word.from;
    }
    line.words.append(words);
}

// Reads what follows a line's own times.
[[nodiscard]] LyricLine readLine(qint64 timeMs, QStringView row)
{
    const QList<TimedPiece> pieces = timedPieces(row.trimmed());
    LyricLine line{timeMs, {}};
    if (pieces.size() == 1) {
        line.text = pieces.constFirst().text;
        return line;
    }
    for (qsizetype index = 0; index < pieces.size(); ++index) {
        // Spaces stand once, whichever side of the tag they were written on.
        QString text = pieces.at(index).text;
        const bool hasSpace = line.text.isEmpty() || line.text.back().isSpace();
        while (hasSpace && !text.isEmpty() && text.front().isSpace()) {
            text.removeFirst();
        }
        const qint64 startMs = pieces.at(index).startMs.value_or(timeMs);
        const bool isLast = index + 1 == pieces.size();
        const qint64 endMs = isLast ? startMs + kUnknownWordMs : *pieces.at(index + 1).startMs;
        addPiece(line, text, startMs, endMs);
    }
    while (!line.text.isEmpty() && line.text.back().isSpace()) {
        line.text.chop(1);
    }
    return line;
}

} // namespace

QString formatLrc(const QList<LyricLine>& lines)
{
    QString text;
    for (const LyricLine& line : lines) {
        // A line break inside a line would start an untimed one.
        QString words = line.words.isEmpty() ? line.text : timedWordsText(line);
        words.replace(QLatin1Char('\r'), QLatin1Char(' '));
        words.replace(QLatin1Char('\n'), QLatin1Char(' '));
        text += QLatin1Char('[') + timeText(line.timeMs) + QLatin1Char(']') + words + QLatin1Char('\n');
    }
    return text;
}

QList<LyricLine> parseLrc(const QString& text)
{
    QList<LyricLine> lines;
    for (QStringView row : QStringView(text).split(QLatin1Char('\n'))) {
        if (row.endsWith(QLatin1Char('\r'))) {
            row.chop(1);
        }
        QList<qint64> times;
        while (row.startsWith(QLatin1Char('['))) {
            const qsizetype close = row.indexOf(QLatin1Char(']'));
            if (close < 0) {
                break;
            }
            const std::optional<qint64> time = timeTag(row.sliced(1, close - 1));
            if (!time) {
                break;
            }
            times.append(*time);
            row = row.sliced(close + 1);
        }
        for (const qint64 time : times) {
            LyricLine line = readLine(time, row);
            // The times of the words belong to one of the times the line is sung at.
            if (times.size() > 1) {
                line.words.clear();
            }
            lines.append(line);
        }
    }
    std::stable_sort(lines.begin(), lines.end(),
                     [](const LyricLine& left, const LyricLine& right) { return left.timeMs < right.timeMs; });
    return lines;
}

LyricsResult lyricsFromSavedText(const QString& text)
{
    LyricsResult result;
    if (text.trimmed().isEmpty()) {
        return result;
    }
    result.found = true;
    result.source = QStringLiteral("saved");
    result.synced = parseLrc(text);
    if (result.synced.isEmpty()) {
        result.plain = text.trimmed();
        return result;
    }
    QStringList words;
    for (const LyricLine& line : result.synced) {
        words.append(line.text);
    }
    result.plain = words.join(QLatin1Char('\n'));
    return result;
}

} // namespace lmp::core::lyrics
