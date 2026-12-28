#include "core/radiometa/StationName.h"

#include <QLatin1StringView>
#include <QRegularExpression>
#include <QStringList>

namespace lmp::core::radiometa {

namespace {

// Longer ones list everything the station plays, to be found by it.
constexpr qsizetype LongestName = 60;
constexpr qsizetype ShortestName = 3;

[[nodiscard]] QString withoutLooseEnds(const QString& name)
{
    constexpr QLatin1StringView LooseEnds{" -|,+/#*"};
    qsizetype start = 0;
    qsizetype end = name.size();
    while (start < end && LooseEnds.contains(name.at(start))) {
        ++start;
    }
    while (end > start && LooseEnds.contains(name.at(end - 1))) {
        --end;
    }
    return name.sliced(start, end - start);
}

// What stands before the first break of a name that is too long.
[[nodiscard]] QString withoutAdvert(const QString& name)
{
    static const QRegularExpression breaks(QStringLiteral(R"(\s(\|+|-+>?|[@–—])\s|[:,]\s)"));
    if (name.size() <= LongestName) {
        return name;
    }
    const qsizetype end = name.indexOf(breaks, ShortestName);
    return end < 0 ? name : name.first(end);
}

[[nodiscard]] QString withCapitals(const QString& name)
{
    QStringList words = name.split(u' ', Qt::SkipEmptyParts);
    for (QString& word : words) {
        const bool isBand = word == QLatin1StringView("fm") || word == QLatin1StringView("am");
        word = isBand ? word.toUpper() : word.first(1).toUpper() + word.sliced(1);
    }
    return words.join(u' ');
}

} // namespace

QString tidyStationName(const QString& name)
{
    static const QRegularExpression quality(QStringLiteral(R"(\b(\d+ ?k(bps|bit/s)?|hls|mp3|aac|hq)\b\+?)"),
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression emptyBrackets(QStringLiteral(R"([(\[][\s,/+-]*[)\]])"));
    static const QRegularExpression pictures(QStringLiteral(R"([\p{So}\p{Sk}\x{FE0F}])"));
    static const QRegularExpression spaceBeforeBracket(QStringLiteral(R"(\s+(?=[)\]]))"));

    QString tidy = name;
    tidy.replace(u'_', u' ').replace(quality, QStringLiteral(" ")).replace(emptyBrackets, QStringLiteral(" "));
    tidy.remove(pictures).remove(spaceBeforeBracket);
    tidy = withoutLooseEnds(withoutAdvert(withoutLooseEnds(tidy.simplified())));
    if (tidy.isEmpty()) {
        return name.trimmed();
    }

    if (!tidy.contains(u' ')) {
        tidy.replace(u'-', u' ');
    }
    return tidy == tidy.toLower() ? withCapitals(tidy) : tidy;
}

} // namespace lmp::core::radiometa
