#pragma once

#include "core/addon/AddonAnswers.h"

#include <QList>
#include <QtGlobal>

#include <optional>

namespace lmp::core::addon {

// Which parts of a recording are the song, when a video has talking around or
// within it. Times are in milliseconds: "recording" ones count from the start
// of the video, "song" ones leave the other parts out.
class SongTimeline {
public:
    // The whole recording is the song.
    SongTimeline() = default;
    // `skips` as parseSkips() gives them: in order, without overlaps.
    explicit SongTimeline(QList<AddonSkip> skips);

    [[nodiscard]] bool isWhole() const { return m_skips.isEmpty(); }
    // How much of the recording is not the song.
    [[nodiscard]] qint64 skippedMs() const;
    [[nodiscard]] qint64 songTime(qint64 recordingMs) const;
    [[nodiscard]] qint64 recordingTime(qint64 songMs) const;
    // The part to skip that plays at this time.
    [[nodiscard]] std::optional<AddonSkip> skipAt(qint64 recordingMs) const;

    friend bool operator==(const SongTimeline&, const SongTimeline&) = default;

private:
    QList<AddonSkip> m_skips;
};

} // namespace lmp::core::addon
