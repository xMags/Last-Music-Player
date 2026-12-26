#include "core/playback/LoudnessMeter.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lmp::core {

namespace {

constexpr double kStepSeconds = 0.1;
// Loudness is taken over 400 ms at a time, each block 100 ms after the last.
constexpr std::size_t kStepsPerBlock = 4;
// Blocks below this are silence.
constexpr double kSilence = -70.0;
// Blocks this far below the rest are quiet passages.
constexpr double kQuietPassage = -10.0;
// What the weighting adds to a tone of 1 kHz.
constexpr double kOffset = -0.691;

// Behind the listener, which sounds louder; the bass channel does not count.
constexpr double kSurroundWeight = 1.41;
constexpr std::size_t kSurroundChannels = 6;
constexpr std::size_t kBassChannel = 3;
// One channel comes out of both speakers.
constexpr double kMonoWeight = 2.0;

[[nodiscard]] double weightOf(std::size_t channel, std::size_t channels)
{
    if (channels == 1) {
        return kMonoWeight;
    }
    if (channels < kSurroundChannels || channel < kBassChannel) {
        return 1.0;
    }
    return channel == kBassChannel ? 0.0 : kSurroundWeight;
}

[[nodiscard]] double loudnessOf(double power)
{
    return power > 0.0 ? kOffset + 10.0 * std::log10(power) : -HUGE_VAL;
}

// Of the blocks louder than `floor`; 0 when there are none.
[[nodiscard]] double meanPowerAbove(const std::vector<double>& blocks, double floor)
{
    double sum = 0.0;
    std::size_t count = 0;
    for (const double power : blocks) {
        if (loudnessOf(power) > floor) {
            sum += power;
            ++count;
        }
    }
    return count == 0 ? 0.0 : sum / static_cast<double>(count);
}

} // namespace

LoudnessMeter::LoudnessMeter(double sampleRate, std::size_t channels)
    : m_sampleRate(sampleRate)
    , m_framesPerStep(std::max<std::size_t>(1, static_cast<std::size_t>(std::lround(sampleRate * kStepSeconds))))
{
    m_channels.reserve(channels);
    for (std::size_t channel = 0; channel < channels; ++channel) {
        m_channels.push_back({headFilter(sampleRate), lowCutFilter(sampleRate), weightOf(channel, channels)});
    }
}

double LoudnessMeter::measuredSeconds() const
{
    return static_cast<double>(m_stepPowers.size()) * kStepSeconds;
}

void LoudnessMeter::add(std::span<const float> samples)
{
    const std::size_t channels = m_channels.size();
    for (std::size_t frame = 0; channels > 0 && (frame + 1) * channels <= samples.size(); ++frame) {
        for (std::size_t index = 0; index < channels; ++index) {
            Channel& channel = m_channels[index];
            const double heard = channel.lowCut.pass(channel.head.pass(samples[frame * channels + index]));
            m_stepSum += channel.weight * heard * heard;
        }
        if (++m_framesInStep == m_framesPerStep) {
            m_stepPowers.push_back(m_stepSum / static_cast<double>(m_framesPerStep));
            m_framesInStep = 0;
            m_stepSum = 0.0;
        }
    }
}

std::optional<double> LoudnessMeter::loudness() const
{
    const std::vector<double> blocks = blockPowers();
    const double overall = loudnessOf(meanPowerAbove(blocks, kSilence));
    const double withoutQuiet = meanPowerAbove(blocks, std::max(kSilence, overall + kQuietPassage));
    if (withoutQuiet <= 0.0) {
        return std::nullopt;
    }
    return loudnessOf(withoutQuiet);
}

std::vector<double> LoudnessMeter::blockPowers() const
{
    std::vector<double> blocks;
    for (std::size_t end = kStepsPerBlock; end <= m_stepPowers.size(); ++end) {
        double sum = 0.0;
        for (std::size_t step = end - kStepsPerBlock; step < end; ++step) {
            sum += m_stepPowers[step];
        }
        blocks.push_back(sum / static_cast<double>(kStepsPerBlock));
    }
    return blocks;
}

double LoudnessMeter::Filter::pass(double sample)
{
    const double held = sample - back[0] * state[0] - back[1] * state[1];
    const double out = forward[0] * held + forward[1] * state[0] + forward[2] * state[1];
    state = {held, state[0]};
    return out;
}

// The two filters of BS.1770, whose tables hold only for 48 kHz, worked out
// for any rate: the lift a head gives to high tones, and the cut below 40 Hz.
LoudnessMeter::Filter LoudnessMeter::headFilter(double sampleRate)
{
    constexpr double Frequency = 1681.974450955533;
    constexpr double GainDb = 3.999843853973347;
    constexpr double Quality = 0.7071752369554196;
    constexpr double BandExponent = 0.4996667741545416;

    const double k = std::tan(std::numbers::pi * Frequency / sampleRate);
    const double high = std::pow(10.0, GainDb / 20.0);
    const double band = std::pow(high, BandExponent);
    const double scale = 1.0 + k / Quality + k * k;
    return {.forward = {(high + band * k / Quality + k * k) / scale, 2.0 * (k * k - high) / scale,
                        (high - band * k / Quality + k * k) / scale},
            .back = {2.0 * (k * k - 1.0) / scale, (1.0 - k / Quality + k * k) / scale}};
}

LoudnessMeter::Filter LoudnessMeter::lowCutFilter(double sampleRate)
{
    constexpr double Frequency = 38.13547087602444;
    constexpr double Quality = 0.5003270373238773;

    const double k = std::tan(std::numbers::pi * Frequency / sampleRate);
    const double scale = 1.0 + k / Quality + k * k;
    return {.forward = {1.0, -2.0, 1.0},
            .back = {2.0 * (k * k - 1.0) / scale, (1.0 - k / Quality + k * k) / scale}};
}

} // namespace lmp::core
