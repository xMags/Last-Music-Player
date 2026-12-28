#pragma once

#include <QObject>

#include <array>

namespace lmp::core {

class PlayerController;
class SettingsStore;

// How fast podcast episodes play on this PC, as the listener chose. Songs and
// radio stations always play as they are.
//
// GUI thread only.
class PodcastSpeed final : public QObject {
    Q_OBJECT

public:
    static constexpr double Normal = 1.0;
    static constexpr std::array Choices{0.8, Normal, 1.2, 1.5, 1.8, 2.0};

    // `player` and `settings` outlive this object.
    PodcastSpeed(PlayerController& player, SettingsStore& settings, QObject* parent = nullptr);

    [[nodiscard]] double speed() const { return m_speed; }
    // Only one of the choices; anything else changes nothing.
    void setSpeed(double speed);

signals:
    void changed();

private:
    void apply();

    PlayerController& m_player;
    SettingsStore& m_settings;
    double m_speed = Normal;
};

} // namespace lmp::core
