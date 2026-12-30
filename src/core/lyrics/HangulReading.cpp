#include "core/lyrics/Pronunciation.h"

#include <QLatin1StringView>

#include <array>

namespace lmp::core::lyrics {

namespace {

constexpr char16_t kFirstSyllable = 0xAC00;
constexpr char16_t kLastSyllable = 0xD7A3;
constexpr int kVowels = 21;
constexpr int kFinals = 28;

// The first consonants, in the order Unicode counts them.
enum Initial { G = 0, N = 2, D = 3, R = 5, M = 6, S = 9, Silent = 11, J = 12 };

constexpr std::array<const char*, 19> kInitialSounds{"g", "kk", "n", "d", "tt", "r", "m", "b", "pp", "s",
                                                     "ss", "",  "j", "jj", "ch", "k", "t", "p", "h"};
constexpr std::array<const char*, kVowels> kVowelSounds{"a",  "ae", "ya", "yae", "eo", "e",  "yeo",
                                                        "ye", "o",  "wa", "wae", "oe", "yo", "u",
                                                        "wo", "we", "wi", "yu",  "eu", "ui", "i"};
// The last consonants before a consonant or a pause, and before a vowel, where
// they are said with the next syllable.
constexpr std::array<const char*, kFinals> kClosedSounds{"",  "k", "k", "k", "n", "n", "n", "t", "l",  "k",
                                                         "m", "l", "l", "l", "p", "l", "m", "p", "p",  "t",
                                                         "t", "ng", "t", "t", "k", "t", "p", ""};
constexpr std::array<const char*, kFinals> kCarriedSounds{"",   "g",  "kk", "ks", "n",  "nj", "n", "d", "r", "lg",
                                                          "lm", "lb", "ls", "lt", "lp", "r",  "m", "b", "ps", "s",
                                                          "ss", "ng", "j",  "ch", "k",  "t",  "p", ""};

struct Block {
    int initial = Silent;
    int vowel = 0;
    int final = 0;
};

[[nodiscard]] bool isBlock(QChar letter)
{
    return letter.unicode() >= kFirstSyllable && letter.unicode() <= kLastSyllable;
}

[[nodiscard]] Block blockOf(QChar letter)
{
    const int index = letter.unicode() - kFirstSyllable;
    return {.initial = index / (kVowels * kFinals), .vowel = index / kFinals % kVowels, .final = index % kFinals};
}

// The end of one syllable and the start of the next, which change each other.
struct Meeting {
    QString end;
    QString start;
};

[[nodiscard]] Meeting meetingOf(int final, int initial)
{
    QString end = QString::fromLatin1(kClosedSounds.at(static_cast<std::size_t>(final)));
    QString start = QString::fromLatin1(kInitialSounds.at(static_cast<std::size_t>(initial)));
    if (initial == Silent) {
        return {.end = QString::fromLatin1(kCarriedSounds.at(static_cast<std::size_t>(final))), .start = {}};
    }

    // A last "h" is breathed into the next consonant: "jota", not "johda".
    constexpr int H = 27;
    constexpr int NH = 6;
    constexpr int LH = 15;
    if (final == H || final == NH || final == LH) {
        start = initial == G ? QStringLiteral("k")
            : initial == D   ? QStringLiteral("t")
            : initial == J   ? QStringLiteral("ch")
                             : start;
        return {.end = final == H && initial == N ? QStringLiteral("n") : end, .start = start};
    }

    const bool meetsL = end == QLatin1StringView("l") || end == QLatin1StringView("n");
    if ((initial == R && meetsL) || (initial == N && end == QLatin1StringView("l"))) {
        return {.end = QStringLiteral("l"), .start = QStringLiteral("l")};
    }
    if (initial == R && !end.isEmpty()) {
        start = QStringLiteral("n");
    }
    // "hamnida", not "hapnida".
    if (start == QLatin1StringView("n") || start == QLatin1StringView("m")) {
        end = end == QLatin1StringView("k") ? QStringLiteral("ng")
            : end == QLatin1StringView("t") ? QStringLiteral("n")
            : end == QLatin1StringView("p") ? QStringLiteral("m")
                                            : end;
    }
    return {.end = end, .start = start};
}

} // namespace

QString readHangul(const QString& text)
{
    QString result;
    for (qsizetype at = 0; at < text.size(); ++at) {
        const QChar letter = text.at(at);
        if (!isBlock(letter)) {
            result += letter;
            continue;
        }

        const Block block = blockOf(letter);
        const bool followsBlock = at > 0 && isBlock(text.at(at - 1));
        if (!followsBlock) {
            result += QLatin1StringView(kInitialSounds.at(static_cast<std::size_t>(block.initial)));
        }
        result += QLatin1StringView(kVowelSounds.at(static_cast<std::size_t>(block.vowel)));

        if (at + 1 < text.size() && isBlock(text.at(at + 1))) {
            const Meeting meeting = meetingOf(block.final, blockOf(text.at(at + 1)).initial);
            result += meeting.end + meeting.start;
        } else {
            result += QLatin1StringView(kClosedSounds.at(static_cast<std::size_t>(block.final)));
        }
    }
    return result;
}

} // namespace lmp::core::lyrics
