#pragma once

#include <QObject>
#include <QVariantAnimation>

#include <functional>

namespace lmp::core {

class PlayerController;
class SongLoudnessFinder;
struct Track;

// Plays loud and quiet songs at about the same level, by turning loud ones
// down and, as far as the volume slider leaves room, quiet ones up. Sound is
// never made louder than it was recorded, so nothing distorts.
//
// The playing song and the next one are measured. Until a song's loudness is
// known it plays as if it were a typical one; the change then comes slowly.
//
// GUI thread only.
class EvenVolume final : public QObject {
    Q_OBJECT

public:
    // What every song is brought to, the level ReplayGain 2.0 uses as well.
    static constexpr double TargetLoudness = -18.0;

    // `player` and `finder` outlive this object. `isOn` is the user's switch.
    EvenVolume(PlayerController& player, SongLoudnessFinder& finder, std::function<bool()> isOn,
               QObject* parent = nullptr);

    // Call when the user's switch changed.
    void refresh();

private:
    // How much the volume is multiplied by.
    [[nodiscard]] double gainOf(const Track& track) const;
    [[nodiscard]] double wantedGain() const;
    void moveToGain();
    void measureNext();

    PlayerController& m_player;
    SongLoudnessFinder& m_finder;
    std::function<bool()> m_isOn;
    QVariantAnimation m_glide;
};

} // namespace lmp::core
