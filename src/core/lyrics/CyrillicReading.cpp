#include "core/lyrics/Pronunciation.h"

#include <QHash>
#include <QLatin1StringView>

namespace lmp::core::lyrics {

namespace {

[[nodiscard]] const QHash<char16_t, QLatin1StringView>& sounds()
{
    static const QHash<char16_t, QLatin1StringView> letters{
        {u'а', QLatin1StringView("a")},  {u'б', QLatin1StringView("b")},  {u'в', QLatin1StringView("v")},
        {u'г', QLatin1StringView("g")},  {u'ґ', QLatin1StringView("g")},  {u'д', QLatin1StringView("d")},
        {u'е', QLatin1StringView("e")},  {u'ё', QLatin1StringView("yo")}, {u'є', QLatin1StringView("ye")},
        {u'ж', QLatin1StringView("zh")}, {u'з', QLatin1StringView("z")},  {u'и', QLatin1StringView("i")},
        {u'і', QLatin1StringView("i")},  {u'ї', QLatin1StringView("yi")}, {u'й', QLatin1StringView("y")},
        {u'к', QLatin1StringView("k")},  {u'л', QLatin1StringView("l")},  {u'м', QLatin1StringView("m")},
        {u'н', QLatin1StringView("n")},  {u'о', QLatin1StringView("o")},  {u'п', QLatin1StringView("p")},
        {u'р', QLatin1StringView("r")},  {u'с', QLatin1StringView("s")},  {u'т', QLatin1StringView("t")},
        {u'у', QLatin1StringView("u")},  {u'ф', QLatin1StringView("f")},  {u'х', QLatin1StringView("kh")},
        {u'ц', QLatin1StringView("ts")}, {u'ч', QLatin1StringView("ch")}, {u'ш', QLatin1StringView("sh")},
        {u'щ', QLatin1StringView("shch")}, {u'ъ', QLatin1StringView("")}, {u'ы', QLatin1StringView("y")},
        {u'ь', QLatin1StringView("")},   {u'э', QLatin1StringView("e")},  {u'ю', QLatin1StringView("yu")},
        {u'я', QLatin1StringView("ya")},
    };
    return letters;
}

[[nodiscard]] bool isVowelOrSign(QChar letter)
{
    static const QString letters = QStringLiteral("аеёиоуыэюяіїєьъ");
    return letters.contains(letter);
}

} // namespace

QString readCyrillic(const QString& text)
{
    QString result;
    QChar before;
    for (const QChar letter : text) {
        const QChar small = letter.toLower();
        const auto sound = sounds().constFind(small.unicode());
        if (sound == sounds().cend()) {
            result += letter;
            before = letter;
            continue;
        }

        // "е" is "ye" where no consonant comes before it: "yeshche", "moye".
        const bool startsWithY = small == u'е' && (!before.isLetter() || isVowelOrSign(before));
        QString said = startsWithY ? QStringLiteral("ye") : QString(*sound);
        if (letter.isUpper() && !said.isEmpty()) {
            said[0] = said.at(0).toUpper();
        }
        result += said;
        before = small;
    }
    return result;
}

} // namespace lmp::core::lyrics
