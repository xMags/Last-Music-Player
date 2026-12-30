#include "core/lyrics/Pronunciation.h"

#include <QHash>
#include <QLatin1StringView>
#include <QList>

namespace lmp::core::lyrics {

namespace {

constexpr char16_t kVirama = u'\u094D';
constexpr char16_t kNukta = u'\u093C';
constexpr char16_t kCandrabindu = u'\u0901';
constexpr char16_t kAnusvara = u'\u0902';
constexpr char16_t kVisarga = u'\u0903';
constexpr char16_t kAvagraha = u'\u093D';

// One vowel with the consonants before it.
struct Syllable {
    // The consonants without the vowel; empty at a vowel of its own.
    QString onset;
    int consonants = 0;
    // The last consonant, as it is written.
    char16_t last = 0;
    QString vowel;
    // The "a" that every consonant has and no letter shows: it is often not said.
    bool isUnwritten = false;
    bool isNasal = false;
    bool isDropped = false;
};

[[nodiscard]] QLatin1StringView consonantOf(char16_t letter)
{
    static const QHash<char16_t, QLatin1StringView> letters{
        {u'क', QLatin1StringView("k")},  {u'ख', QLatin1StringView("kh")}, {u'ग', QLatin1StringView("g")},
        {u'घ', QLatin1StringView("gh")}, {u'ङ', QLatin1StringView("n")},  {u'च', QLatin1StringView("ch")},
        {u'छ', QLatin1StringView("chh")}, {u'ज', QLatin1StringView("j")}, {u'झ', QLatin1StringView("jh")},
        {u'ञ', QLatin1StringView("n")},  {u'ट', QLatin1StringView("t")},  {u'ठ', QLatin1StringView("th")},
        {u'ड', QLatin1StringView("d")},  {u'ढ', QLatin1StringView("dh")}, {u'ण', QLatin1StringView("n")},
        {u'त', QLatin1StringView("t")},  {u'थ', QLatin1StringView("th")}, {u'द', QLatin1StringView("d")},
        {u'ध', QLatin1StringView("dh")}, {u'न', QLatin1StringView("n")},  {u'प', QLatin1StringView("p")},
        {u'फ', QLatin1StringView("ph")}, {u'ब', QLatin1StringView("b")},  {u'भ', QLatin1StringView("bh")},
        {u'म', QLatin1StringView("m")},  {u'य', QLatin1StringView("y")},  {u'र', QLatin1StringView("r")},
        {u'ल', QLatin1StringView("l")},  {u'ळ', QLatin1StringView("l")},  {u'व', QLatin1StringView("v")},
        {u'श', QLatin1StringView("sh")}, {u'ष', QLatin1StringView("sh")}, {u'स', QLatin1StringView("s")},
        {u'ह', QLatin1StringView("h")},
    };
    return letters.value(letter);
}

// The letters a dot below gives another sound.
[[nodiscard]] QLatin1StringView dottedConsonantOf(char16_t letter)
{
    switch (letter) {
    case u'क':
        return QLatin1StringView("q");
    case u'ज':
        return QLatin1StringView("z");
    case u'फ':
        return QLatin1StringView("f");
    default:
        return consonantOf(letter);
    }
}

[[nodiscard]] QLatin1StringView vowelOf(char16_t letter)
{
    static const QHash<char16_t, QLatin1StringView> letters{
        {u'अ', QLatin1StringView("a")},       {u'आ', QLatin1StringView("aa")},      {u'\u093E', QLatin1StringView("aa")},
        {u'इ', QLatin1StringView("i")},       {u'\u093F', QLatin1StringView("i")},  {u'ई', QLatin1StringView("ee")},
        {u'\u0940', QLatin1StringView("ee")}, {u'उ', QLatin1StringView("u")},       {u'\u0941', QLatin1StringView("u")},
        {u'ऊ', QLatin1StringView("oo")},      {u'\u0942', QLatin1StringView("oo")}, {u'ऋ', QLatin1StringView("ri")},
        {u'\u0943', QLatin1StringView("ri")}, {u'ए', QLatin1StringView("e")},       {u'\u0947', QLatin1StringView("e")},
        {u'ऍ', QLatin1StringView("e")},       {u'\u0945', QLatin1StringView("e")},  {u'ऐ', QLatin1StringView("ai")},
        {u'\u0948', QLatin1StringView("ai")}, {u'ओ', QLatin1StringView("o")},       {u'\u094B', QLatin1StringView("o")},
        {u'ऑ', QLatin1StringView("o")},       {u'\u0949', QLatin1StringView("o")},  {u'औ', QLatin1StringView("au")},
        {u'\u094C', QLatin1StringView("au")},
    };
    return letters.value(letter);
}

[[nodiscard]] bool isLongVowelThatShortens(const QString& vowel)
{
    return vowel == QLatin1StringView("aa") || vowel == QLatin1StringView("ee") || vowel == QLatin1StringView("oo");
}

[[nodiscard]] QString shortened(const QString& vowel)
{
    if (vowel == QLatin1StringView("aa")) {
        return QStringLiteral("a");
    }
    return vowel == QLatin1StringView("ee") ? QStringLiteral("i") : QStringLiteral("u");
}

void addConsonant(Syllable& syllable, const QString& sound, char16_t letter)
{
    // "acchha" and "achchha" are written "accha".
    const bool doublesCh = syllable.onset.endsWith(QLatin1StringView("ch")) && sound.startsWith(QLatin1StringView("ch"));
    if (doublesCh) {
        syllable.onset.chop(2);
        syllable.onset += QLatin1StringView("cch");
    } else if (syllable.last == u'ज' && letter == u'ञ') {
        syllable.onset.chop(1);
        syllable.onset += QLatin1StringView("gy");
    } else if (letter == u'व' && syllable.consonants > 0) {
        syllable.onset += QLatin1Char('w');
    } else {
        syllable.onset += sound;
    }
    ++syllable.consonants;
    syllable.last = letter;
}

[[nodiscard]] QList<Syllable> syllablesOf(QStringView word)
{
    QList<Syllable> syllables;
    bool joinsNext = false;
    for (qsizetype at = 0; at < word.size(); ++at) {
        const char16_t letter = word.at(at).unicode();
        if (const QLatin1StringView plain = consonantOf(letter); !plain.isEmpty()) {
            const bool isDotted = at + 1 < word.size() && word.at(at + 1).unicode() == kNukta;
            if (!joinsNext) {
                syllables.append(Syllable{.vowel = QStringLiteral("a"), .isUnwritten = true});
            }
            addConsonant(syllables.last(), QString(isDotted ? dottedConsonantOf(letter) : plain), letter);
            joinsNext = false;
            continue;
        }
        if (letter == kVirama) {
            joinsNext = !syllables.isEmpty();
            continue;
        }
        if (letter == kAnusvara || letter == kCandrabindu) {
            if (!syllables.isEmpty()) {
                syllables.last().isNasal = true;
            }
            continue;
        }
        if (letter == kVisarga && !syllables.isEmpty()) {
            syllables.append(Syllable{.onset = QStringLiteral("h"), .consonants = 1, .isDropped = true});
            continue;
        }
        const QLatin1StringView vowel = vowelOf(letter);
        if (vowel.isEmpty()) {
            continue;
        }
        const bool isSign = letter >= u'\u093E' && letter <= u'\u094C';
        if (isSign && !syllables.isEmpty()) {
            syllables.last().vowel = vowel;
            syllables.last().isUnwritten = false;
        } else {
            syllables.append(Syllable{.vowel = QString(vowel)});
        }
    }
    // A last consonant without its vowel, as "जगत्" writes it.
    if (joinsNext) {
        syllables.last().isDropped = true;
    }
    return syllables;
}

// The unwritten "a" is not said at a word's end, nor between two syllables
// that both have a vowel: "चलते" is "chalte", "समझना" "samajhna".
void dropSilentVowels(QList<Syllable>& syllables)
{
    const qsizetype count = syllables.size();
    if (count < 2) {
        return;
    }
    Syllable& last = syllables.last();
    // "mitra" and "satya" need it to be said at all.
    const bool endsHard = last.consonants > 1 && (last.last == u'य' || last.last == u'र' || last.last == u'व');
    if (last.isUnwritten && !last.isNasal && !endsHard) {
        last.isDropped = true;
    }
    for (qsizetype at = count - 2; at > 0; --at) {
        Syllable& syllable = syllables[at];
        const Syllable& before = syllables.at(at - 1);
        const Syllable& after = syllables.at(at + 1);
        const bool isBetweenVowels = !before.isNasal && !after.isDropped && after.consonants == 1;
        if (syllable.isUnwritten && !syllable.isNasal && syllable.consonants == 1 && isBetweenVowels) {
            syllable.isDropped = true;
        }
    }
}

// How the vowel of `syllables[at]` is written where it stands.
[[nodiscard]] QString vowelAt(const QList<Syllable>& syllables, qsizetype at)
{
    const Syllable& syllable = syllables.at(at);
    const bool isLast = at + 1 == syllables.size();
    if (isLast) {
        const bool isShort = isLongVowelThatShortens(syllable.vowel) && !syllable.onset.isEmpty()
            && !(syllable.isNasal && syllable.vowel == QLatin1StringView("aa"));
        return isShort ? shortened(syllable.vowel) : syllable.vowel;
    }

    const Syllable& after = syllables.at(at + 1);
    if (syllable.vowel == QLatin1StringView("ee") && (after.onset.isEmpty() || after.onset == QLatin1StringView("y"))) {
        return QStringLiteral("i");
    }
    // "rahna" is said and written "rehna".
    const bool softens = syllable.isUnwritten && after.isDropped && after.onset == QLatin1StringView("h")
        && at + 2 < syllables.size();
    return softens ? QStringLiteral("e") : syllable.vowel;
}

[[nodiscard]] QString nasalBefore(const QList<Syllable>& syllables, qsizetype at)
{
    const QString next = at + 1 < syllables.size() ? syllables.at(at + 1).onset : QString();
    const bool isLabial = next.startsWith(QLatin1Char('p')) || next.startsWith(QLatin1Char('b'))
        || next.startsWith(QLatin1Char('m')) || next.startsWith(QLatin1Char('f'));
    return isLabial ? QStringLiteral("m") : QStringLiteral("n");
}

// Short words that everyone writes in a way of their own.
[[nodiscard]] QString everydayWord(QStringView word)
{
    static const QHash<QString, QString> words{
        {QStringLiteral("में"), QStringLiteral("mein")}, {QStringLiteral("वो"), QStringLiteral("wo")},
        {QStringLiteral("वह"), QStringLiteral("woh")},   {QStringLiteral("यह"), QStringLiteral("yeh")},
        {QStringLiteral("ॐ"), QStringLiteral("om")},
    };
    return words.value(word.toString());
}

[[nodiscard]] QString readWord(QStringView word)
{
    if (const QString known = everydayWord(word); !known.isEmpty()) {
        return known;
    }
    QList<Syllable> syllables = syllablesOf(word);
    dropSilentVowels(syllables);

    QString said;
    for (qsizetype at = 0; at < syllables.size(); ++at) {
        const Syllable& syllable = syllables.at(at);
        const bool glides = syllable.onset.isEmpty() && syllable.vowel == QLatin1StringView("e") && !said.isEmpty()
            && !said.endsWith(QLatin1Char('u'));
        said += glides ? QStringLiteral("y") : syllable.onset;
        if (syllable.isDropped) {
            continue;
        }
        said += vowelAt(syllables, at);
        if (syllable.isNasal) {
            said += nasalBefore(syllables, at);
        }
    }
    return said;
}

[[nodiscard]] bool belongsToWord(QChar letter)
{
    const char16_t code = letter.unicode();
    const bool isDigitOrStop = code >= u'\u0964' && code <= u'\u096F';
    return code >= u'\u0900' && code <= u'\u097F' && !isDigitOrStop && code != kAvagraha;
}

} // namespace

QString readDevanagari(const QString& text)
{
    constexpr char16_t FirstDigit = u'\u0966';
    constexpr char16_t LastDigit = u'\u096F';
    // Letters with a dot below as the letter and its dot.
    const QString letters = text.normalized(QString::NormalizationForm_D);
    QString result;
    qsizetype at = 0;
    bool hasRead = false;
    while (at < letters.size()) {
        qsizetype end = at;
        while (end < letters.size() && belongsToWord(letters.at(end))) {
            ++end;
        }
        if (end > at) {
            result += readWord(QStringView(letters).sliced(at, end - at));
            hasRead = true;
            at = end;
            continue;
        }
        const char16_t code = letters.at(at).unicode();
        if (code >= FirstDigit && code <= LastDigit) {
            result += QChar(u'0' + (code - FirstDigit));
        } else if (code == u'\u0964' || code == u'\u0965') {
            result += QLatin1Char('.');
        } else if (code != kAvagraha) {
            result += letters.at(at);
        }
        ++at;
    }
    // Other scripts must not come out in pieces.
    return hasRead ? result.normalized(QString::NormalizationForm_C) : text;
}

} // namespace lmp::core::lyrics
