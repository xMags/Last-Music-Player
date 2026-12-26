#include "core/model/SongLength.h"

#include "core/model/Track.h"

#include <algorithm>
#include <cmath>

namespace lmp::core {

QString songLengthText(const Track& track)
{
    if (track.durationSeconds > 0.0) {
        return songLengthText(track.durationSeconds);
    }
    // Earlier versions stored this text for files that did not say their length.
    return track.durationText == QLatin1StringView("0:00") ? QString() : track.durationText;
}

QString songLengthText(double seconds)
{
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return {};
    }
    return clockText(seconds);
}

QString clockText(double seconds)
{
    constexpr qint64 kMinute = 60;
    constexpr qint64 kHour = 60 * kMinute;
    const qint64 whole = std::isfinite(seconds) ? static_cast<qint64>(std::max(0.0, seconds)) : 0;
    const auto twoDigits = [](qint64 number) { return QStringLiteral("%1").arg(number, 2, 10, QLatin1Char('0')); };
    if (whole < kHour) {
        return QStringLiteral("%1:%2").arg(whole / kMinute).arg(twoDigits(whole % kMinute));
    }
    return QStringLiteral("%1:%2:%3").arg(whole / kHour).arg(twoDigits(whole % kHour / kMinute),
                                                             twoDigits(whole % kMinute));
}

} // namespace lmp::core
