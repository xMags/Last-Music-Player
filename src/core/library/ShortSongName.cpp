#include "core/library/ShortSongName.h"

#include "core/library/SameSong.h"
#include "core/model/DisplayTitle.h"

#include <QRegularExpression>

#include <algorithm>

namespace lmp::core {

namespace {

// Brackets a title starts with are part of its name: "(I Can't Get No) Satisfaction".
[[nodiscard]] QString withoutBrackets(QString name)
{
    static const QRegularExpression innermostGroup(QStringLiteral(R"((?<=\S)\s*[([【][^()[\]【】]*[)\]】])"));
    qsizetype lengthBefore = 0;
    do {
        lengthBefore = name.size();
        name.remove(innermostGroup);
    } while (name.size() < lengthBefore);
    return name.trimmed();
}

[[nodiscard]] bool namesArtist(const QString& part, const QString& artist)
{
    const QString name = comparableText(part);
    const QStringList artists = mainArtists(artist);
    return !name.isEmpty() && std::ranges::any_of(artists, [&name](const QString& each) {
        return comparableText(each) == name;
    });
}

// Long dashes set off a tagline. A hyphen may also join a film and its song,
// so there only words about the recording count.
[[nodiscard]] bool isTagline(const QString& dash, const QString& part)
{
    static const QRegularExpression recordingNote(
        QStringLiteral(R"(\b(?:remaster(?:ed)?|remix|version|edit)\b|^title track$)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    return dash != QLatin1StringView("-") || recordingNote.match(part).hasMatch();
}

} // namespace

QString shortSongName(const QString& title, const QString& artist)
{
    const QString name = withoutBrackets(displayTitle(title));
    static const QRegularExpression aroundDash(QStringLiteral(R"(^(.+?)\s+([-\x{2013}\x{2014}])\s+(.+)$)"));
    const QRegularExpressionMatch parts = aroundDash.match(name);
    if (!parts.hasMatch()) {
        return name;
    }

    const QString before = parts.captured(1);
    const QString after = parts.captured(3);
    if (namesArtist(before, artist)) {
        return after;
    }
    return namesArtist(after, artist) || isTagline(parts.captured(2), after) ? before : name;
}

} // namespace lmp::core
