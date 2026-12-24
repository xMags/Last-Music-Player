#include "core/model/SongLength.h"

#include "core/model/Track.h"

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
    const qint64 whole = static_cast<qint64>(seconds);
    return QStringLiteral("%1:%2").arg(whole / 60).arg(whole % 60, 2, 10, QLatin1Char('0'));
}

} // namespace lmp::core
