#include "core/addon/SongTimeline.h"

#include <algorithm>
#include <utility>

namespace lmp::core::addon {

SongTimeline::SongTimeline(QList<AddonSkip> skips)
    : m_skips(std::move(skips))
{
}

qint64 SongTimeline::skippedMs() const
{
    qint64 skipped = 0;
    for (const AddonSkip& skip : m_skips) {
        skipped += skip.endMs - skip.startMs;
    }
    return skipped;
}

qint64 SongTimeline::songTime(qint64 recordingMs) const
{
    qint64 skipped = 0;
    for (const AddonSkip& skip : m_skips) {
        if (recordingMs <= skip.startMs) {
            break;
        }
        skipped += std::min(recordingMs, skip.endMs) - skip.startMs;
    }
    return recordingMs - skipped;
}

qint64 SongTimeline::recordingTime(qint64 songMs) const
{
    qint64 recordingMs = songMs;
    for (const AddonSkip& skip : m_skips) {
        if (recordingMs < skip.startMs) {
            break;
        }
        recordingMs += skip.endMs - skip.startMs;
    }
    return recordingMs;
}

std::optional<AddonSkip> SongTimeline::skipAt(qint64 recordingMs) const
{
    const auto skip = std::ranges::find_if(m_skips, [recordingMs](const AddonSkip& candidate) {
        return candidate.startMs <= recordingMs && recordingMs < candidate.endMs;
    });
    return skip != m_skips.cend() ? std::optional(*skip) : std::nullopt;
}

} // namespace lmp::core::addon
