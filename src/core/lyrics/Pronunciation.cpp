#include "core/lyrics/Pronunciation.h"

#include <QChar>

#include <algorithm>
#include <utility>

namespace lmp::core::lyrics {

namespace {

// Punjabi's and Gujarati's letters stand in the order of Hindi's, this far on.
constexpr char16_t kGurmukhiOffset = 0x0100;
constexpr char16_t kGujaratiOffset = 0x0180;
constexpr char16_t kTippi = 0x0A70;
constexpr char16_t kAddak = 0x0A71;
constexpr char16_t kAnusvara = 0x0902;

[[nodiscard]] bool isKana(QChar letter)
{
    return letter.script() == QChar::Script_Hiragana || letter.script() == QChar::Script_Katakana;
}

[[nodiscard]] bool isRead(QChar letter)
{
    switch (letter.script()) {
    case QChar::Script_Devanagari:
    case QChar::Script_Gurmukhi:
    case QChar::Script_Gujarati:
    case QChar::Script_Hangul:
    case QChar::Script_Cyrillic:
        return true;
    default:
        return false;
    }
}

[[nodiscard]] bool isChinese(QChar letter)
{
    return letter.script() == QChar::Script_Han;
}

[[nodiscard]] QString inDevanagari(const QString& text)
{
    QString result;
    result.reserve(text.size());
    for (const QChar letter : text) {
        if (letter.script() == QChar::Script_Gujarati) {
            result.append(QChar(letter.unicode() - kGujaratiOffset));
        } else if (letter.unicode() == kTippi) {
            result.append(QChar(kAnusvara));
        } else if (letter.unicode() == kAddak) {
            continue;
        } else if (letter.script() == QChar::Script_Gurmukhi) {
            result.append(QChar(letter.unicode() - kGurmukhiOffset));
        } else {
            result.append(letter);
        }
    }
    return result;
}

[[nodiscard]] QString withCapital(QString text)
{
    const auto first = std::find_if(text.begin(), text.end(), [](QChar letter) { return letter.isLetterOrNumber(); });
    if (first != text.end()) {
        *first = first->toUpper();
    }
    return text;
}

} // namespace

Pronunciation::Pronunciation(ReadChinese readChinese)
    : m_readChinese(std::move(readChinese))
{
}

bool Pronunciation::canRead(const QStringList& lines) const
{
    const auto holds = [&lines](bool (*matches)(QChar)) {
        return std::any_of(lines.cbegin(), lines.cend(), [matches](const QString& line) {
            return std::any_of(line.cbegin(), line.cend(), matches);
        });
    };
    // Japanese says Chinese characters its own way.
    if (holds(&isKana)) {
        return false;
    }
    return holds(&isRead) || (m_readChinese && holds(&isChinese));
}

QString Pronunciation::of(const QString& line) const
{
    if (!canRead({line})) {
        return {};
    }
    QString said = readCyrillic(readHangul(readDevanagari(inDevanagari(line))));
    if (m_readChinese && std::any_of(said.cbegin(), said.cend(), &isChinese)) {
        said = m_readChinese(said);
    }
    return withCapital(said.simplified());
}

} // namespace lmp::core::lyrics
