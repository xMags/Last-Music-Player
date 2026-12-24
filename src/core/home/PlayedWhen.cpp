#include "core/home/PlayedWhen.h"

#include <QCoreApplication>

namespace lmp::core::home {

namespace {

constexpr qint64 MinuteMs = 60'000;
constexpr qint64 DayMs = 24 * 60 * MinuteMs;

struct PlayedWhen {
    Q_DECLARE_TR_FUNCTIONS(PlayedWhen)
};

} // namespace

QString relativePlayedText(const QString& isoTime, const QDateTime& now)
{
    const QString value = isoTime.trimmed();
    if (value.isEmpty()) {
        return {};
    }
    QDateTime time = QDateTime::fromString(value, Qt::ISODateWithMs);
    if (!time.isValid()) {
        time = QDateTime::fromString(value, Qt::ISODate);
    }
    if (!time.isValid()) {
        return PlayedWhen::tr("Recently played");
    }
    const qint64 elapsed = time.msecsTo(now);
    if (elapsed < 0) {
        return elapsed > -DayMs ? PlayedWhen::tr("Just now") : PlayedWhen::tr("Recently played");
    }
    const qint64 minutes = elapsed / MinuteMs;
    if (minutes < 1) {
        return PlayedWhen::tr("Just now");
    }
    if (minutes < 60) {
        return PlayedWhen::tr("%n min ago", nullptr, static_cast<int>(minutes));
    }
    const qint64 hours = minutes / 60;
    if (hours < 24) {
        return PlayedWhen::tr("%n hr ago", nullptr, static_cast<int>(hours));
    }
    const qint64 days = hours / 24;
    return days == 1 ? PlayedWhen::tr("Yesterday") : PlayedWhen::tr("%n day(s) ago", nullptr, static_cast<int>(days));
}

} // namespace lmp::core::home
