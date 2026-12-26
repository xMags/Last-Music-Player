#pragma once

#include "core/addon/AddonSongIdentity.h"
#include "core/addon/SongTimeline.h"

#include <QObject>

#include <cstdint>
#include <functional>
#include <optional>

namespace lmp::core {
class PlayerController;
struct Track;
namespace mode {
class ModeService;
} // namespace mode
} // namespace lmp::core

namespace lmp::core::addon {

class AddonClient;
class AddonList;

// Passes over the parts of a video that are not the song, such as talking
// before it. The addon that plays the song is asked for them each time one
// starts. Seeking into the middle of such a part plays it.
//
// GUI thread only.
class SongSkipper final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        PlayerController& player;
        const mode::ModeService& mode;
        const AddonList& addons;
        AddonClient& client;
        // The addon's song that plays as this one (AddonTrackSourceResolver).
        std::function<std::optional<AddonSongIdentity>(const Track&)> playedAs;
        // The user's switch.
        std::function<bool()> isOn;
    };

    // Everything in `dependencies` outlives this object.
    explicit SongSkipper(Dependencies dependencies, QObject* parent = nullptr);

    // The current song's; whole until its addon says otherwise.
    [[nodiscard]] const SongTimeline& timeline() const { return m_timeline; }

signals:
    void timelineChanged();

private:
    enum class Arrival { ByPlaying, ByNews };

    void startSong();
    void askOnce();
    void setTimeline(const SongTimeline& timeline);
    void skip(Arrival arrival);
    [[nodiscard]] qint64 positionMs() const;
    [[nodiscard]] bool leavesASong(const SongTimeline& timeline) const;

    Dependencies m_deps;
    SongTimeline m_timeline;
    bool m_isAsked = false;
    // An answer for a song that no longer plays is dropped.
    std::uint64_t m_request = 0;
};

} // namespace lmp::core::addon
