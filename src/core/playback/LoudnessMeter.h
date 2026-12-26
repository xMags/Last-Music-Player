#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace lmp::core {

// How loud a recording sounds on the whole, in LUFS, measured the way
// ITU-R BS.1770-4 describes: pitches weighted as people hear them, and quiet
// passages left out. A full-scale tone is about -3, a loud pop song -8, a
// quiet recording -20.
class LoudnessMeter {
public:
    LoudnessMeter(double sampleRate, std::size_t channels);

    [[nodiscard]] double sampleRate() const { return m_sampleRate; }
    [[nodiscard]] std::size_t channels() const { return m_channels.size(); }
    [[nodiscard]] double measuredSeconds() const;

    // Samples from -1 to 1, one of each channel in turn.
    void add(std::span<const float> samples);
    // Nothing for silence, or for less than about half a second of sound.
    [[nodiscard]] std::optional<double> loudness() const;

private:
    // One second-order filter: its factors, and what it remembers.
    struct Filter {
        std::array<double, 3> forward{};
        std::array<double, 2> back{};
        std::array<double, 2> state{};

        [[nodiscard]] double pass(double sample);
    };
    struct Channel {
        Filter head;
        Filter lowCut;
        double weight = 1.0;
    };

    [[nodiscard]] static Filter headFilter(double sampleRate);
    [[nodiscard]] static Filter lowCutFilter(double sampleRate);
    [[nodiscard]] std::vector<double> blockPowers() const;

    double m_sampleRate = 0.0;
    std::vector<Channel> m_channels;
    // The sound's power over each tenth of a second.
    std::vector<double> m_stepPowers;
    std::size_t m_framesPerStep = 0;
    std::size_t m_framesInStep = 0;
    double m_stepSum = 0.0;
};

} // namespace lmp::core
