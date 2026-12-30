#include <QObject>
#include <QString>
#include <QTest>

#include "core/playback/AudioQuality.h"

using lmp::core::AudioQuality;
using lmp::core::audioFormatSummary;
using lmp::core::audioQualityOf;
using lmp::platform::AudioCodec;
using lmp::platform::AudioFormat;

Q_DECLARE_METATYPE(AudioQuality)

namespace {

[[nodiscard]] AudioFormat format(AudioCodec codec, int bits, int rate, int bitrate = 0)
{
    AudioFormat value;
    value.codec = codec;
    value.bitsPerSample = bits;
    value.sampleRateHz = rate;
    value.channels = 2;
    value.bitrate = bitrate;
    return value;
}

} // namespace

class AudioQualityTest : public QObject {
    Q_OBJECT

private slots:
    void quality_data();
    void quality();
    void summary_data();
    void summary();
};

void AudioQualityTest::quality_data()
{
    QTest::addColumn<AudioFormat>("input");
    QTest::addColumn<AudioQuality>("expected");

    QTest::newRow("CD FLAC") << format(AudioCodec::Flac, 16, 44100) << AudioQuality::Lossless;
    QTest::newRow("48 kHz ALAC") << format(AudioCodec::Alac, 16, 48000) << AudioQuality::Lossless;
    QTest::newRow("WAV") << format(AudioCodec::Pcm, 16, 44100) << AudioQuality::Lossless;
    QTest::newRow("24-bit 44.1 kHz FLAC") << format(AudioCodec::Flac, 24, 44100) << AudioQuality::HiResLossless;
    QTest::newRow("16-bit 96 kHz FLAC") << format(AudioCodec::Flac, 16, 96000) << AudioQuality::HiResLossless;
    QTest::newRow("24-bit 96 kHz ALAC") << format(AudioCodec::Alac, 24, 96000) << AudioQuality::HiResLossless;
    // The decoder's output depth of a compressed stream says nothing about the song.
    QTest::newRow("AAC") << format(AudioCodec::Aac, 16, 44100, 320000) << AudioQuality::Standard;
    QTest::newRow("hi-rate AAC") << format(AudioCodec::Aac, 24, 96000) << AudioQuality::Standard;
    QTest::newRow("MP3") << format(AudioCodec::Mp3, 16, 44100) << AudioQuality::Standard;
    QTest::newRow("Opus") << format(AudioCodec::Opus, 16, 48000) << AudioQuality::Standard;
    QTest::newRow("CD APE") << format(AudioCodec::Ape, 16, 44100) << AudioQuality::Lossless;
    QTest::newRow("24-bit WavPack") << format(AudioCodec::WavPack, 24, 96000) << AudioQuality::HiResLossless;
    QTest::newRow("DSD") << format(AudioCodec::Dsd, 1, 2822400) << AudioQuality::HiResLossless;
    QTest::newRow("DTS") << format(AudioCodec::Dts, 24, 48000) << AudioQuality::Standard;
    QTest::newRow("unknown") << AudioFormat{} << AudioQuality::Standard;
    QTest::newRow("other") << format(AudioCodec::Other, 24, 96000) << AudioQuality::Standard;
}

void AudioQualityTest::quality()
{
    QFETCH(AudioFormat, input);
    QFETCH(AudioQuality, expected);
    QCOMPARE(audioQualityOf(input), expected);
}

void AudioQualityTest::summary_data()
{
    QTest::addColumn<AudioFormat>("input");
    QTest::addColumn<QString>("expected");

    QTest::newRow("hi-res FLAC") << format(AudioCodec::Flac, 24, 96000) << QStringLiteral("24-bit · 96 kHz · FLAC");
    QTest::newRow("CD FLAC") << format(AudioCodec::Flac, 16, 44100) << QStringLiteral("16-bit · 44.1 kHz · FLAC");
    QTest::newRow("192 kHz") << format(AudioCodec::Alac, 24, 192000) << QStringLiteral("24-bit · 192 kHz · ALAC");
    QTest::newRow("88.2 kHz") << format(AudioCodec::Flac, 24, 88200) << QStringLiteral("24-bit · 88.2 kHz · FLAC");
    QTest::newRow("AAC") << format(AudioCodec::Aac, 16, 44100, 320008) << QStringLiteral("44.1 kHz · 320 kbps · AAC");
    QTest::newRow("DSD") << format(AudioCodec::Dsd, 1, 2822400) << QStringLiteral("1-bit · 2.822 MHz · DSD");
    QTest::newRow("missing depth") << format(AudioCodec::Flac, 0, 44100) << QStringLiteral("44.1 kHz · FLAC");
    QTest::newRow("nothing") << AudioFormat{} << QString();
}

void AudioQualityTest::summary()
{
    QFETCH(AudioFormat, input);
    QFETCH(QString, expected);
    QCOMPARE(audioFormatSummary(input), expected);
}

QTEST_GUILESS_MAIN(AudioQualityTest)
#include "tst_audio_quality.moc"
