#include "ui/broadcasts/EpisodeText.h"

#include <QLocale>

#include <algorithm>
#include <array>
#include <cmath>

namespace lmp::ui {

namespace {

struct Topic {
    QLatin1StringView id;
    const char* name;
};

constexpr std::array Topics{
    Topic{QLatin1StringView("news"), QT_TRANSLATE_NOOP("EpisodeText", "News")},
    Topic{QLatin1StringView("comedy"), QT_TRANSLATE_NOOP("EpisodeText", "Comedy")},
    Topic{QLatin1StringView("true-crime"), QT_TRANSLATE_NOOP("EpisodeText", "True crime")},
    Topic{QLatin1StringView("history"), QT_TRANSLATE_NOOP("EpisodeText", "History")},
    Topic{QLatin1StringView("science"), QT_TRANSLATE_NOOP("EpisodeText", "Science")},
    Topic{QLatin1StringView("technology"), QT_TRANSLATE_NOOP("EpisodeText", "Technology")},
    Topic{QLatin1StringView("business"), QT_TRANSLATE_NOOP("EpisodeText", "Business")},
    Topic{QLatin1StringView("sport"), QT_TRANSLATE_NOOP("EpisodeText", "Sport")},
    Topic{QLatin1StringView("stories"), QT_TRANSLATE_NOOP("EpisodeText", "Stories")},
    Topic{QLatin1StringView("society"), QT_TRANSLATE_NOOP("EpisodeText", "Society")},
    Topic{QLatin1StringView("health"), QT_TRANSLATE_NOOP("EpisodeText", "Health")},
    Topic{QLatin1StringView("education"), QT_TRANSLATE_NOOP("EpisodeText", "Education")},
    Topic{QLatin1StringView("arts"), QT_TRANSLATE_NOOP("EpisodeText", "Arts")},
    Topic{QLatin1StringView("music"), QT_TRANSLATE_NOOP("EpisodeText", "Music")},
    Topic{QLatin1StringView("film-and-tv"), QT_TRANSLATE_NOOP("EpisodeText", "Film and TV")},
    Topic{QLatin1StringView("kids"), QT_TRANSLATE_NOOP("EpisodeText", "Kids and family")},
    Topic{QLatin1StringView("religion"), QT_TRANSLATE_NOOP("EpisodeText", "Religion")},
    Topic{QLatin1StringView("leisure"), QT_TRANSLATE_NOOP("EpisodeText", "Leisure")},
};

constexpr qint64 MinutesPerHour = 60;

} // namespace

QString EpisodeText::length(double seconds)
{
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return {};
    }
    const qint64 minutes = std::max<qint64>(1, std::llround(seconds / 60.0));
    if (minutes < MinutesPerHour) {
        return tr("%1 min").arg(minutes);
    }
    const qint64 hours = minutes / MinutesPerHour;
    const qint64 rest = minutes % MinutesPerHour;
    return rest > 0 ? tr("%1 hr %2 min").arg(hours).arg(rest) : tr("%1 hr").arg(hours);
}

QString EpisodeText::left(double seconds)
{
    const QString text = length(seconds);
    //: How much of an episode is still to be heard, such as "23 min left".
    return text.isEmpty() ? QString() : tr("%1 left").arg(text);
}

QString EpisodeText::played()
{
    return tr("Played");
}

QString EpisodeText::date(const QString& day, QDate today)
{
    const QDate date = QDate::fromString(day, Qt::ISODate);
    if (!date.isValid()) {
        return {};
    }
    // British English writes the day first, as this form does.
    const QLocale language;
    const QLocale names =
        language.language() == QLocale::English ? QLocale(QLocale::English, QLocale::UnitedKingdom) : language;
    return names.toString(date, date.year() == today.year() ? QStringLiteral("d MMM") : QStringLiteral("d MMM yyyy"));
}

QString EpisodeText::topic(const QString& idOrName)
{
    const auto known = std::ranges::find_if(Topics, [&idOrName](const Topic& topic) {
        return idOrName == topic.id || idOrName == QLatin1StringView(topic.name);
    });
    return known == Topics.end() ? idOrName : tr(known->name);
}

QString EpisodeText::topic(const core::catalog::PodcastTopic& topic)
{
    const QString known = EpisodeText::topic(topic.id);
    return known == topic.id ? topic.name : known;
}

} // namespace lmp::ui
