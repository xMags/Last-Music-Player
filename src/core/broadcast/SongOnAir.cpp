#include "core/broadcast/SongOnAir.h"

#include "core/model/DisplayTitle.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace lmp::core::broadcast {

namespace {

constexpr QLatin1StringView PartSeparator(" - ");

// "Artist+-+Song", as in a web address.
[[nodiscard]] QString withSpaces(QString title)
{
    if (!title.contains(u' ')) {
        title.replace(u'+', u' ');
    }
    return title.simplified();
}

[[nodiscard]] QString withoutWebAddresses(QString text)
{
    static const QRegularExpression address(
        QStringLiteral(R"((?:https?://\S+|\bwww\.\S+|)"
                       R"(\b[\w-]+(?:\.[\w-]+)*\.(?:com|net|org|info|in|fm)\b(?:[./]\S*)?),?)"),
        QRegularExpression::CaseInsensitiveOption);
    text.remove(address);
    return text.simplified();
}

// " - Song" from a station that left out the artist.
[[nodiscard]] QString withoutLooseDashes(QString text)
{
    static const QRegularExpression looseDashes(QStringLiteral(R"(^[\s-]+|[\s-]+$)"));
    return text.remove(looseDashes);
}

[[nodiscard]] bool isNumber(const QString& text)
{
    return !text.isEmpty() && std::ranges::all_of(text, [](QChar character) { return character.isDigit(); });
}

[[nodiscard]] bool hasLetter(const QString& text)
{
    return std::ranges::any_of(text, [](QChar character) { return character.isLetter(); });
}

[[nodiscard]] bool saysNothing(const QString& part)
{
    static const QRegularExpression unknown(QStringLiteral(R"(^(?:unknown(?:\s+(?:artist|title|track))?|n/a)$)"),
                                            QRegularExpression::CaseInsensitiveOption);
    return !hasLetter(part) || unknown.match(part).hasMatch();
}

// One word with a digit in it: "2026-12-28-2000-en-v1.master".
[[nodiscard]] bool isFileName(const QString& title)
{
    return !title.contains(u' ')
           && std::ranges::any_of(title, [](QChar character) { return character.isDigit(); });
}

} // namespace

QString songOnAir(const QString& sentTitle, const QString& stationName)
{
    QStringList parts;
    for (const QString& sentPart : withSpaces(sentTitle).split(QString(PartSeparator))) {
        const QString part = withoutLooseDashes(withoutWebAddresses(sentPart));
        // A number is part of the name where others stand beside it ("Mukesh Hits - 38").
        if (isNumber(part) || !saysNothing(part)) {
            parts.append(part);
        }
    }
    const QString song = displayTitle(parts.join(PartSeparator));
    const bool isStation = song.compare(stationName.simplified(), Qt::CaseInsensitive) == 0;
    return isStation || saysNothing(song) || isFileName(song) ? QString() : song;
}

} // namespace lmp::core::broadcast
