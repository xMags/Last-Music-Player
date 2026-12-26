#include <QTest>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

#include "core/playback/LoudnessMeter.h"

using lmp::core::LoudnessMeter;

namespace {

// A tone in every channel whose bit is set in `sounding`.
[[nodiscard]] std::vector<float> tone(double sampleRate, std::size_t channels, double seconds, double frequency,
                                      double peakDb, unsigned sounding = ~0U)
{
    const auto frames = static_cast<std::size_t>(sampleRate * seconds);
    const double peak = std::pow(10.0, peakDb / 20.0);
    std::vector<float> samples(frames * channels, 0.0F);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const double phase = 2.0 * std::numbers::pi * frequency * static_cast<double>(frame) / sampleRate;
        for (std::size_t channel = 0; channel < channels; ++channel) {
            if ((sounding >> channel & 1U) != 0) {
                samples[frame * channels + channel] = static_cast<float>(peak * std::sin(phase));
            }
        }
    }
    return samples;
}

[[nodiscard]] double loudnessOf(LoudnessMeter& meter)
{
    return meter.loudness().value_or(0.0);
}

} // namespace

// The figures come from ITU-R BS.1770-4 and the test signals of EBU Tech 3341.
class LoudnessMeterTest : public QObject {
    Q_OBJECT

private slots:
    void aToneReadsAsTheStandardSays_data();
    void aToneReadsAsTheStandardSays();
    void quietPassagesAreLeftOut();
    void bassAndSurroundChannelsAreWeighted();
    void aMonoSongIsAsLoudAsTheSameInBothChannels();
    void silenceHasNoLoudness();
    void piecesOfAnySizeAddUp();
};

void LoudnessMeterTest::aToneReadsAsTheStandardSays_data()
{
    QTest::addColumn<double>("sampleRate");
    QTest::addColumn<unsigned>("sounding");
    QTest::addColumn<double>("peakDb");
    QTest::addColumn<double>("expected");
    QTest::newRow("full scale in one channel") << 48000.0 << 1U << 0.0 << -3.01;
    QTest::newRow("both channels at -23") << 48000.0 << 3U << -23.0 << -23.0;
    QTest::newRow("44.1 kHz") << 44100.0 << 3U << -23.0 << -23.0;
    QTest::newRow("96 kHz") << 96000.0 << 3U << -33.0 << -33.0;
}

void LoudnessMeterTest::aToneReadsAsTheStandardSays()
{
    QFETCH(double, sampleRate);
    QFETCH(unsigned, sounding);
    QFETCH(double, peakDb);
    QFETCH(double, expected);
    LoudnessMeter meter(sampleRate, 2);
    meter.add(tone(sampleRate, 2, 5.0, 997.0, peakDb, sounding));
    QVERIFY2(std::abs(loudnessOf(meter) - expected) < 0.1, qPrintable(QString::number(loudnessOf(meter))));
    QVERIFY(std::abs(meter.measuredSeconds() - 5.0) < 0.11);
}

void LoudnessMeterTest::quietPassagesAreLeftOut()
{
    LoudnessMeter meter(48000.0, 2);
    meter.add(tone(48000.0, 2, 10.0, 1000.0, -36.0));
    meter.add(tone(48000.0, 2, 60.0, 1000.0, -23.0));
    meter.add(tone(48000.0, 2, 10.0, 1000.0, -36.0));
    QVERIFY2(std::abs(loudnessOf(meter) + 23.0) < 0.1, qPrintable(QString::number(loudnessOf(meter))));
}

void LoudnessMeterTest::bassAndSurroundChannelsAreWeighted()
{
    LoudnessMeter bass(48000.0, 6);
    bass.add(tone(48000.0, 6, 2.0, 997.0, -20.0, 1U << 3));
    QVERIFY(!bass.loudness());

    LoudnessMeter surround(48000.0, 6);
    surround.add(tone(48000.0, 6, 2.0, 997.0, -20.0, 1U << 4));
    QVERIFY(std::abs(loudnessOf(surround) - (-23.01 + 1.49)) < 0.1);
}

void LoudnessMeterTest::aMonoSongIsAsLoudAsTheSameInBothChannels()
{
    LoudnessMeter mono(44100.0, 1);
    mono.add(tone(44100.0, 1, 3.0, 440.0, -12.0));
    LoudnessMeter stereo(44100.0, 2);
    stereo.add(tone(44100.0, 2, 3.0, 440.0, -12.0));
    QVERIFY(std::abs(loudnessOf(mono) - loudnessOf(stereo)) < 0.01);
}

void LoudnessMeterTest::silenceHasNoLoudness()
{
    LoudnessMeter meter(48000.0, 2);
    QVERIFY(!meter.loudness());
    meter.add(std::vector<float>(48000 * 4, 0.0F));
    QVERIFY(!meter.loudness());

    LoudnessMeter tooShort(48000.0, 2);
    tooShort.add(tone(48000.0, 2, 0.3, 997.0, -10.0));
    QVERIFY(!tooShort.loudness());
}

void LoudnessMeterTest::piecesOfAnySizeAddUp()
{
    const std::vector<float> samples = tone(48000.0, 2, 3.0, 300.0, -14.0);
    LoudnessMeter whole(48000.0, 2);
    whole.add(samples);
    LoudnessMeter pieces(48000.0, 2);
    constexpr std::size_t PieceSize = 2 * 1777;
    for (std::size_t from = 0; from < samples.size(); from += PieceSize) {
        pieces.add(std::span(samples).subspan(from, std::min(PieceSize, samples.size() - from)));
    }
    QCOMPARE(loudnessOf(pieces), loudnessOf(whole));
}

QTEST_GUILESS_MAIN(LoudnessMeterTest)
#include "tst_loudness_meter.moc"
