#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <stop_token>
#include <utility>
#include <vector>

#include "core/decoding/OwnFormats.h"
#include "core/decoding/SoundFile.h"
#include "core/decoding/SoundFileLoudnessReader.h"
#include "core/decoding/SoundFileTagReader.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::decoding::SoundBlock;
using lmp::core::decoding::SoundFile;
using lmp::platform::AudioCodec;
namespace decoding = lmp::core::decoding;

namespace {

// Two and a half seconds at 8 kHz: tests/data/sound/make_samples.py.
constexpr int RampFrames = 20000;

[[nodiscard]] QString sample(const char* name)
{
    return QFINDTESTDATA(QStringLiteral("../data/sound/") + QLatin1StringView(name));
}

// Every sound codec FFmpeg knows how to decode (ffmpeg -codecs).
constexpr const char* KnownCodecs =
    "8svx_exp 8svx_fib aac aac_latm ac3 acelp.kelvin adpcm_4xm adpcm_adx adpcm_afc adpcm_agm adpcm_aica "
    "adpcm_argo adpcm_circus adpcm_citrix adpcm_ct adpcm_dtk adpcm_ea adpcm_ea_maxis_xa adpcm_ea_r1 "
    "adpcm_ea_r2 adpcm_ea_r3 adpcm_ea_xas adpcm_g722 adpcm_g726 adpcm_g726le adpcm_ima_acorn adpcm_ima_alp "
    "adpcm_ima_amv adpcm_ima_apc adpcm_ima_apm adpcm_ima_cunning adpcm_ima_dat4 adpcm_ima_dk3 adpcm_ima_dk4 "
    "adpcm_ima_ea_eacs adpcm_ima_ea_sead adpcm_ima_escape adpcm_ima_hvqm2 adpcm_ima_hvqm4 adpcm_ima_iss "
    "adpcm_ima_magix adpcm_ima_moflex adpcm_ima_mtf adpcm_ima_oki adpcm_ima_pda adpcm_ima_qt adpcm_ima_rad "
    "adpcm_ima_smjpeg adpcm_ima_ssi adpcm_ima_wav adpcm_ima_ws adpcm_ima_xbox adpcm_ms adpcm_mtaf adpcm_n64 "
    "adpcm_psx adpcm_psxc adpcm_rhetorex adpcm_sanyo adpcm_sbpro_2 adpcm_sbpro_3 adpcm_sbpro_4 adpcm_swf "
    "adpcm_thp adpcm_thp_le adpcm_vima adpcm_xa adpcm_xmd adpcm_yamaha adpcm_zork ahx alac amr_nb amr_wb "
    "apac ape aptx aptx_hd atrac1 atrac3 atrac3al atrac3p atrac3pal atrac9 avc binkaudio_dct binkaudio_rdft "
    "bmv_audio bonk cbd2_dpcm codec2 comfortnoise cook derf_dpcm dfpwm dolby_e dsd_lsbf dsd_lsbf_planar "
    "dsd_msbf dsd_msbf_planar dsicinaudio dss_sp dst dts dvaudio eac3 evrc fastaudio flac ftr g723_1 g728 "
    "g729 gremlin_dpcm gsm gsm_ms hca hcom iac ilbc imc interplay_dpcm interplayacm lc3 mace3 mace6 "
    "metasound misc4 mlp mp1 mp2 mp3 mp3adu mp3on4 mp4als msnsiren musepack7 musepack8 nellymoser opus osq "
    "paf_audio pcm_alaw pcm_bluray pcm_dvd pcm_dvda pcm_f16le pcm_f24le pcm_f32be pcm_f32le pcm_f64be "
    "pcm_f64le pcm_lxf pcm_mulaw pcm_s16be pcm_s16be_planar pcm_s16le pcm_s16le_planar pcm_s24be pcm_s24daud "
    "pcm_s24le pcm_s24le_planar pcm_s32be pcm_s32le pcm_s32le_planar pcm_s64be pcm_s64le pcm_s8 "
    "pcm_s8_planar pcm_sga pcm_u16be pcm_u16le pcm_u24be pcm_u24le pcm_u32be pcm_u32le pcm_u8 pcm_vidc qcelp "
    "qdm2 qdmc qoa ra_144 ra_288 ralf rka roq_dpcm s302m sbc sdx2_dpcm shorten sipr siren smackaudio "
    "sol_dpcm speex tak truehd truespeech tta twinvq vmdaudio vorbis wady_dpcm wavarc wavesynth wavpack "
    "westwood_snd1 wmalossless wmapro wmav1 wmav2 wmavoice xan_dpcm xma1 xma2";

// The rule the lossless samples were made by: every sample says where it is.
[[nodiscard]] int leftAt(int frame)
{
    return (frame % 400) * 20 - 4000 + frame / 4;
}

[[nodiscard]] int rightAt(int frame)
{
    return -static_cast<int>(std::floor(leftAt(frame) / 2.0));
}

[[nodiscard]] int asInt16(float value)
{
    return static_cast<int>(std::lround(value * 32768.0F));
}

[[nodiscard]] std::vector<float> readToTheEnd(SoundFile& file)
{
    std::vector<float> samples;
    while (const std::optional<SoundBlock> block = file.read()) {
        samples.insert(samples.end(), block->samples.begin(), block->samples.end());
    }
    return samples;
}

// The first frame that isn't what the rule says; -1 when all are.
[[nodiscard]] int firstWrongFrame(const std::vector<float>& samples, int channels, int startFrame)
{
    const int frames = static_cast<int>(samples.size()) / channels;
    for (int i = 0; i < frames; ++i) {
        const std::size_t at = static_cast<std::size_t>(i) * channels;
        const bool isLeftRight = asInt16(samples[at]) == leftAt(startFrame + i);
        const bool isRightRight = channels == 1 || asInt16(samples[at + 1]) == rightAt(startFrame + i);
        if (!isLeftRight || !isRightRight) {
            return i;
        }
    }
    return -1;
}

// How much of the sound is a 440 Hz tone, from 0 to 1.
[[nodiscard]] double shareOf440Hz(const std::vector<float>& samples, int channels, int rate)
{
    double sine = 0;
    double cosine = 0;
    double power = 0;
    const std::size_t frames = samples.size() / channels;
    for (std::size_t i = 0; i < frames; ++i) {
        const double value = samples[i * channels];
        const double angle = 2 * std::numbers::pi * 440 * static_cast<double>(i) / rate;
        sine += value * std::sin(angle);
        cosine += value * std::cos(angle);
        power += value * value;
    }
    return 2 * (sine * sine + cosine * cosine) / (static_cast<double>(frames) * power);
}

struct FreeDecoder {
    void operator()(AVCodecContext* codec) const { avcodec_free_context(&codec); }
    void operator()(AVPacket* packet) const { av_packet_free(&packet); }
    void operator()(AVFrame* frame) const { av_frame_free(&frame); }
};
using CodecContext = std::unique_ptr<AVCodecContext, FreeDecoder>;
using Packet = std::unique_ptr<AVPacket, FreeDecoder>;
using Frame = std::unique_ptr<AVFrame, FreeDecoder>;

// The first channel of what a decoder made.
void appendFirstChannel(std::vector<float>& samples, const AVFrame& frame)
{
    const bool isPlanar = av_sample_fmt_is_planar(static_cast<AVSampleFormat>(frame.format)) != 0;
    const bool isWhole = av_get_packed_sample_fmt(static_cast<AVSampleFormat>(frame.format)) == AV_SAMPLE_FMT_S16;
    const int step = isPlanar ? 1 : frame.ch_layout.nb_channels;
    for (int i = 0; i < frame.nb_samples; ++i) {
        const int at = i * step;
        if (isWhole) {
            samples.push_back(static_cast<float>(reinterpret_cast<const std::int16_t*>(frame.data[0])[at]) / 32768.0F);
        } else {
            samples.push_back(reinterpret_cast<const float*>(frame.data[0])[at]);
        }
    }
}

// Decodes sound cut into packets of one size; empty when any of it fails.
[[nodiscard]] std::vector<float> decodePackets(AVCodecContext& codec, const QByteArray& sound, int packetSize)
{
    std::vector<float> samples;
    const Packet packet(av_packet_alloc());
    const Frame frame(av_frame_alloc());
    for (qsizetype at = 0; at < sound.size(); at += packetSize) {
        const int size = static_cast<int>(std::min<qsizetype>(packetSize, sound.size() - at));
        if (av_new_packet(packet.get(), size) < 0) {
            return {};
        }
        std::copy_n(sound.constData() + at, size, packet->data);
        const bool isTaken = avcodec_send_packet(&codec, packet.get()) >= 0;
        av_packet_unref(packet.get());
        if (!isTaken) {
            return {};
        }
        while (avcodec_receive_frame(&codec, frame.get()) >= 0) {
            appendFirstChannel(samples, *frame);
        }
    }
    return samples;
}

// What a byte of a telephone's sound stands for, as 16 bits.
[[nodiscard]] int lawValue(int code, bool isALaw)
{
    const int bits = isALaw ? code ^ 0x55 : ~code & 0xFF;
    const int segment = (bits >> 4) & 7;
    const int step = bits & 15;
    int size = (((step << 3) + 132) << segment) - 132;
    if (isALaw) {
        size = segment == 0 ? (step << 4) + 8 : ((step << 4) + 264) << (segment - 1);
    }
    const bool isNegative = isALaw == ((bits & 0x80) == 0);
    return isNegative ? -size : size;
}

[[nodiscard]] int lawByte(double value, bool isALaw)
{
    int closest = 0;
    for (int code = 1; code < 256; ++code) {
        const auto miss = [value, isALaw](int of) { return std::abs(value * 32768 - lawValue(of, isALaw)); };
        closest = miss(code) < miss(closest) ? code : closest;
    }
    return closest;
}

void appendWhole(QByteArray& sound, qint64 value, int bits, bool isUnsigned, bool isHighFirst)
{
    const qint64 stored = isUnsigned ? value + (qint64{1} << (bits - 1)) : value;
    for (int i = 0; i < bits; i += 8) {
        const int shift = isHighFirst ? bits - 8 - i : i;
        sound.append(static_cast<char>((stored >> shift) & 0xFF));
    }
}

// Half as loud as can be, in samples of the kind a codec stores, with no header.
[[nodiscard]] bool writeBareTone(const QString& path, const QByteArray& codecName, int rate, int channels, double seconds)
{
    const QByteArray kind = codecName.mid(4);
    const bool isLaw = kind.endsWith("law");
    const bool isHighFirst = kind.endsWith("be");
    // The number in names like s24le.
    const int bits = isLaw ? 8 : kind.mid(1, kind == "s8" || kind == "u8" ? 1 : 2).toInt();

    QByteArray sound;
    for (int i = 0; i < static_cast<int>(rate * seconds) * channels; ++i) {
        const double value = 0.5 * std::sin(2 * std::numbers::pi * 440 * (i / channels) / rate);
        if (isLaw) {
            sound.append(static_cast<char>(lawByte(value, kind == "alaw")));
        } else if (kind.startsWith('f')) {
            const qint64 stored = bits == 64 ? std::bit_cast<qint64>(value)
                                             : std::bit_cast<qint32>(static_cast<float>(value));
            appendWhole(sound, stored, bits, false, isHighFirst);
        } else {
            const qint64 stored = std::llround(value * std::ldexp(1.0, bits - 1));
            appendWhole(sound, stored, bits, kind.startsWith('u'), isHighFirst);
        }
    }
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(sound) == sound.size();
}

class SilentSystem final : public lmp::platform::ITagReader,
                           public lmp::platform::IShellThumbnail,
                           public lmp::platform::ILoudnessReader {
public:
    Result<lmp::platform::TrackTags> read(const QString&) override
    {
        lmp::platform::TrackTags tags;
        tags.title = QStringLiteral("From the system");
        tags.durationSeconds = duration;
        return tags;
    }
    std::optional<QByteArray> thumbnail(const QString&) override { return QByteArray("system"); }
    Result<double> measure(const QString&, const std::stop_token&) const override
    {
        return Failure::of(failure);
    }

    double duration = 0;
    FailureKind failure = FailureKind::Unknown;
};

} // namespace

class SoundFileTest : public QObject {
    Q_OBJECT

private slots:
    void losslessFilesComeOutExactly_data();
    void losslessFilesComeOutExactly();
    void aJumpLandsOnTheSample_data();
    void aJumpLandsOnTheSample();
    void compressedFilesSoundRight_data();
    void compressedFilesSoundRight();
    void aJumpPastTheEndIsTheEnd();
    void trackerMusicPlays();
    void endlessMusicFadesOut();
    void everySoundCodecIsBuiltIn();
    void packetsNoFileHoldsSoundRight_data();
    void packetsNoFileHoldsSoundRight();
    void bareSamplesAreReadByTheirExtension_data();
    void bareSamplesAreReadByTheirExtension();
    void aWavFileWithABareNameIsStillOne();
    void tagsAndCoverAreRead_data();
    void tagsAndCoverAreRead();
    void brokenFilesFail();
    void aCutOffFilePlaysAsFarAsItGoes();
    void damagedFilesNeverStopTheApp();
    void aPlaylistLeadsNowhere();
    void extensionsAreKnownInAnyCase();
    void theSystemReadsItsOwnFormats();
    void loudnessIsMeasuredWhereTheSystemCanNot();
};

void SoundFileTest::losslessFilesComeOutExactly_data()
{
    QTest::addColumn<AudioCodec>("codec");
    QTest::addColumn<int>("channels");
    QTest::newRow("fast.ape") << AudioCodec::Ape << 2;
    QTest::newRow("normal.ape") << AudioCodec::Ape << 2;
    QTest::newRow("extra-high.ape") << AudioCodec::Ape << 1;
    QTest::newRow("tagged.wv") << AudioCodec::WavPack << 2;
    QTest::newRow("ramp.tta") << AudioCodec::Tta << 2;
    QTest::newRow("ramp.shn") << AudioCodec::Shorten << 2;
    QTest::newRow("tagged.aiff") << AudioCodec::Pcm << 2;
    QTest::newRow("ramp.caf") << AudioCodec::Alac << 2;
    QTest::newRow("ramp.mka") << AudioCodec::Flac << 2;
    QTest::newRow("ramp.w64") << AudioCodec::Pcm << 2;
    QTest::newRow("ramp.au") << AudioCodec::Pcm << 2;
}

void SoundFileTest::losslessFilesComeOutExactly()
{
    QFETCH(const AudioCodec, codec);
    QFETCH(const int, channels);
    const auto file = SoundFile::open(sample(QTest::currentDataTag()));
    QVERIFY2(file, qPrintable(file ? QString() : file.failure().detail));
    SoundFile& sound = *file.value();

    QCOMPARE(sound.storedFormat().codec, codec);
    QCOMPARE(sound.storedFormat().bitsPerSample, 16);
    QCOMPARE(sound.storedFormat().sampleRateHz, 8000);
    QCOMPARE(sound.sampleRateHz(), 8000);
    QCOMPARE(sound.channels(), channels);
    QVERIFY2(std::abs(sound.durationSeconds() - 2.5) < 0.002, qPrintable(QString::number(sound.durationSeconds())));

    const std::vector<float> samples = readToTheEnd(sound);
    QCOMPARE(samples.size(), static_cast<std::size_t>(RampFrames) * channels);
    QCOMPARE(firstWrongFrame(samples, channels, 0), -1);
}

void SoundFileTest::aJumpLandsOnTheSample_data()
{
    losslessFilesComeOutExactly_data();
}

void SoundFileTest::aJumpLandsOnTheSample()
{
    QFETCH(const int, channels);
    const auto file = SoundFile::open(sample(QTest::currentDataTag()));
    QVERIFY(file);
    SoundFile& sound = *file.value();

    // Forward, back, to the start, and from the very end.
    for (const int frame : {16001, 4003, 0, 12345}) {
        QVERIFY(sound.seek(frame / 8000.0));
        const std::optional<SoundBlock> block = sound.read();
        QVERIFY(block);
        QVERIFY(std::abs(block->startSeconds - frame / 8000.0) < 1e-6);
        QCOMPARE(firstWrongFrame(block->samples, channels, frame), -1);

        const std::vector<float> rest = readToTheEnd(sound);
        const auto frames = static_cast<int>((block->samples.size() + rest.size()) / channels);
        QCOMPARE(frames, RampFrames - frame);
    }
}

void SoundFileTest::compressedFilesSoundRight_data()
{
    QTest::addColumn<AudioCodec>("codec");
    QTest::addColumn<int>("rate");
    QTest::addColumn<int>("channels");
    QTest::addColumn<double>("seconds");
    QTest::newRow("surround.ac3") << AudioCodec::Ac3 << 48000 << 2 << 1.5;
    QTest::newRow("tone.eac3") << AudioCodec::Ac3 << 48000 << 2 << 1.5;
    QTest::newRow("tone.dts") << AudioCodec::Dts << 48000 << 2 << 1.5;
    QTest::newRow("tone.thd") << AudioCodec::TrueHd << 48000 << 2 << 1.5;
    QTest::newRow("tone.mp2") << AudioCodec::Other << 48000 << 2 << 1.5;
    QTest::newRow("tone.oga") << AudioCodec::Vorbis << 48000 << 2 << 1.5;
    QTest::newRow("tone.ogg") << AudioCodec::Opus << 48000 << 2 << 1.5;
    QTest::newRow("tone.adx") << AudioCodec::Other << 24000 << 2 << 1.5;
    QTest::newRow("tone.amr") << AudioCodec::Other << 8000 << 1 << 1.5;
    QTest::newRow("tone.voc") << AudioCodec::Pcm << 8000 << 1 << 1.5;
    QTest::newRow("tone.dsf") << AudioCodec::Dsd << 88200 << 1 << 0.244;
    QTest::newRow("tone.dff") << AudioCodec::Dsd << 88200 << 1 << 0.244;
    QTest::newRow("tone.sbc") << AudioCodec::Other << 48000 << 2 << 1.5;
    QTest::newRow("tone.lc3") << AudioCodec::Other << 48000 << 2 << 1.5;
    QTest::newRow("tone.vag") << AudioCodec::Other << 16000 << 1 << 1.5;
    QTest::newRow("tone.8svx") << AudioCodec::Other << 16000 << 1 << 1.5;
    // Written by hand: tests/data/sound/rare_encoders.py.
    QTest::newRow("rare/acorn.rpl") << AudioCodec::Other << 16000 << 1 << 0.5;
    QTest::newRow("rare/agm.wav") << AudioCodec::Other << 16000 << 1 << 0.445;
    QTest::newRow("rare/arcade.genh") << AudioCodec::Other << 16000 << 1 << 0.448;
    QTest::newRow("rare/archiver.wa") << AudioCodec::Other << 16000 << 1 << 0.496;
    QTest::newRow("rare/bonk.bonk") << AudioCodec::Other << 16000 << 1 << 0.448;
    QTest::newRow("rare/court.wav") << AudioCodec::Other << 16000 << 1 << 1.6;
    QTest::newRow("rare/criware.ahx") << AudioCodec::Other << 22050 << 1 << 0.522;
    QTest::newRow("rare/criware.hca") << AudioCodec::Other << 16000 << 1 << 0.448;
    QTest::newRow("rare/cuberoot.aifc") << AudioCodec::Other << 16000 << 1 << 0.5;
    QTest::newRow("rare/derf.adp") << AudioCodec::Other << 22050 << 1 << 0.5;
    QTest::newRow("rare/doubling.8svx") << AudioCodec::Other << 16000 << 1 << 0.5;
    QTest::newRow("rare/eurocom.musx") << AudioCodec::Other << 16000 << 1 << 0.497;
    QTest::newRow("rare/fastaudio.moflex") << AudioCodec::Other << 16000 << 1 << 0.496;
    QTest::newRow("rare/float16.wav") << AudioCodec::Pcm << 16000 << 1 << 0.5;
    QTest::newRow("rare/float24.wav") << AudioCodec::Pcm << 16000 << 1 << 0.5;
    QTest::newRow("rare/framework.fwse") << AudioCodec::Other << 16000 << 1 << 0.5;
    QTest::newRow("rare/highest-first.dsf") << AudioCodec::Dsd << 88200 << 1 << 0.244;
    QTest::newRow("rare/ima.moflex") << AudioCodec::Other << 16000 << 1 << 0.448;
    QTest::newRow("rare/interplay.acm") << AudioCodec::Other << 16000 << 1 << 0.448;
    QTest::newRow("rare/macintosh.hcom") << AudioCodec::Other << 22050 << 1 << 0.5;
    QTest::newRow("rare/marian.apc") << AudioCodec::Other << 16000 << 1 << 0.5;
    QTest::newRow("rare/mtaf.mtaf") << AudioCodec::Other << 48000 << 2 << 0.496;
    QTest::newRow("rare/nintendo.aifc") << AudioCodec::Other << 16000 << 1 << 0.5;
    QTest::newRow("rare/sony.at9") << AudioCodec::Other << 48000 << 1 << 0.491;
    QTest::newRow("rare/wady.way") << AudioCodec::Other << 16000 << 1 << 0.5;
    QTest::newRow("rare/xmd.xmd") << AudioCodec::Other << 16000 << 1 << 0.5;
}

void SoundFileTest::compressedFilesSoundRight()
{
    QFETCH(const AudioCodec, codec);
    QFETCH(const int, rate);
    QFETCH(const int, channels);
    QFETCH(const double, seconds);
    const auto file = SoundFile::open(sample(QTest::currentDataTag()));
    QVERIFY2(file, qPrintable(file ? QString() : file.failure().detail));
    SoundFile& sound = *file.value();

    QCOMPARE(sound.storedFormat().codec, codec);
    QCOMPARE(sound.sampleRateHz(), rate);
    QCOMPARE(sound.channels(), channels);
    QVERIFY2(std::abs(sound.durationSeconds() - seconds) < 0.05, qPrintable(QString::number(sound.durationSeconds())));

    const std::vector<float> samples = readToTheEnd(sound);
    const double played = static_cast<double>(samples.size()) / channels / rate;
    QVERIFY2(std::abs(played - sound.durationSeconds()) < 0.05, qPrintable(QString::number(played)));
    const float peak = std::abs(*std::ranges::max_element(samples, {}, [](float value) { return std::abs(value); }));
    QVERIFY2(peak > 0.4F && peak <= 1.0F, qPrintable(QString::number(peak)));
    const double share = shareOf440Hz(samples, channels, rate);
    QVERIFY2(share > 0.9, qPrintable(QString::number(share)));

    // It goes on in the middle, and to the same end.
    QVERIFY(sound.seek(played / 2));
    const std::vector<float> half = readToTheEnd(sound);
    const double left = static_cast<double>(half.size()) / channels / rate;
    QVERIFY2(std::abs(left - played / 2) < 0.03, qPrintable(QString::number(left)));
    QVERIFY(shareOf440Hz(half, channels, rate) > 0.9);
}

void SoundFileTest::aJumpPastTheEndIsTheEnd()
{
    const auto file = SoundFile::open(sample("fast.ape"));
    QVERIFY(file);
    QVERIFY(file.value()->seek(60));
    QVERIFY(!file.value()->read());
    // And back again.
    QVERIFY(file.value()->seek(1));
    QVERIFY(file.value()->read());
}

void SoundFileTest::trackerMusicPlays()
{
    const auto file = SoundFile::open(sample("tone.mod"));
    QVERIFY2(file, qPrintable(file ? QString() : file.failure().detail));
    SoundFile& sound = *file.value();
    QCOMPARE(sound.tags().title, QStringLiteral("Paper boats"));
    // Thirteen rows; its last note may ring on.
    QVERIFY2(std::abs(sound.durationSeconds() - 1.56) < 0.01, qPrintable(QString::number(sound.durationSeconds())));

    const std::vector<float> samples = readToTheEnd(sound);
    const double played = static_cast<double>(samples.size()) / sound.channels() / sound.sampleRateHz();
    QVERIFY2(played > 1.5 && played < 1.7, qPrintable(QString::number(played)));
    QVERIFY(*std::ranges::max_element(samples) > 0.4F);
}

void SoundFileTest::endlessMusicFadesOut()
{
    const auto file = SoundFile::open(sample("tone.nsf"));
    QVERIFY2(file, qPrintable(file ? QString() : file.failure().detail));
    SoundFile& sound = *file.value();
    QCOMPARE(sound.durationSeconds(), 150.0);
    QCOMPARE(sound.tags().album, QStringLiteral("Evening pier"));
    QCOMPARE(sound.tags().artist, QStringLiteral("Mara Quill"));

    const auto loudest = [](const SoundBlock& block) {
        return std::abs(*std::ranges::max_element(block.samples, {}, [](float value) { return std::abs(value); }));
    };
    QVERIFY(sound.seek(140));
    const std::optional<SoundBlock> before = sound.read();
    QVERIFY(before);
    QVERIFY(loudest(*before) > 0.15F);

    SoundBlock last;
    while (std::optional<SoundBlock> block = sound.read()) {
        last = std::move(*block);
    }
    QVERIFY(loudest(last) < 0.01F);
    QVERIFY2(std::abs(last.startSeconds - 150) < 0.1, qPrintable(QString::number(last.startSeconds)));
}

void SoundFileTest::everySoundCodecIsBuiltIn()
{
    QStringList missing;
    for (const QString& name : QString::fromLatin1(KnownCodecs).split(QLatin1Char(' '))) {
        const AVCodecDescriptor* codec = avcodec_descriptor_get_by_name(name.toLatin1().constData());
        if (codec == nullptr || avcodec_find_decoder(codec->id) == nullptr) {
            missing.append(name);
        }
    }
    QCOMPARE(missing, QStringList());

    // Lists of other files and addresses stay out.
    for (const char* name : {"hls", "dash", "concat", "rtsp", "sdp", "imf"}) {
        QVERIFY2(av_find_input_format(name) == nullptr, name);
    }
}

// FFmpeg has these decoders, but reads no file that holds such sound.
void SoundFileTest::packetsNoFileHoldsSoundRight_data()
{
    QTest::addColumn<QString>("codecName");
    QTest::addColumn<int>("rate");
    QTest::addColumn<int>("channels");
    QTest::addColumn<int>("packetSize");
    QTest::addColumn<double>("seconds");
    QTest::newRow("adu") << QStringLiteral("mp3adu") << 32000 << 1 << 288 << 0.54;
    QTest::newRow("circus") << QStringLiteral("adpcm_circus") << 16000 << 1 << 1000 << 0.5;
    QTest::newRow("hvqm2") << QStringLiteral("adpcm_ima_hvqm2") << 16000 << 1 << 512 << 0.4428;
    QTest::newRow("hvqm4") << QStringLiteral("adpcm_ima_hvqm4") << 16000 << 1 << 512 << 0.4428;
    QTest::newRow("lowest-first") << QStringLiteral("dsd_lsbf") << 352800 << 1 << 4096 << 0.2438;
    QTest::newRow("magix") << QStringLiteral("adpcm_ima_magix") << 16000 << 2 << 520 << 0.48;
    QTest::newRow("pda") << QStringLiteral("adpcm_ima_pda") << 16000 << 1 << 512 << 0.4445;
    QTest::newRow("psxc") << QStringLiteral("adpcm_psxc") << 16000 << 1 << 17 << 0.5;
}

void SoundFileTest::packetsNoFileHoldsSoundRight()
{
    QFETCH(const QString, codecName);
    QFETCH(const int, rate);
    QFETCH(const int, channels);
    QFETCH(const int, packetSize);
    QFETCH(const double, seconds);
    const QByteArray fileName = QByteArray("rare/") + QTest::currentDataTag() + ".packets";
    QFile file(sample(fileName.constData()));
    QVERIFY(file.open(QIODevice::ReadOnly));

    const AVCodecDescriptor* description = avcodec_descriptor_get_by_name(codecName.toLatin1().constData());
    QVERIFY(description != nullptr);
    const AVCodec* decoder = avcodec_find_decoder(description->id);
    QVERIFY(decoder != nullptr);
    const CodecContext codec(avcodec_alloc_context3(decoder));
    codec->sample_rate = rate;
    codec->block_align = packetSize;
    codec->bits_per_coded_sample = 4;
    av_channel_layout_default(&codec->ch_layout, channels);
    QVERIFY(avcodec_open2(codec.get(), decoder, nullptr) >= 0);

    const std::vector<float> samples = decodePackets(*codec, file.readAll(), packetSize);
    const double played = static_cast<double>(samples.size()) / rate;
    QVERIFY2(std::abs(played - seconds) < 0.01, qPrintable(QString::number(played)));
    const double share = shareOf440Hz(samples, 1, rate);
    QVERIFY2(share > 0.9, qPrintable(QString::number(share)));
}

void SoundFileTest::bareSamplesAreReadByTheirExtension_data()
{
    QTest::addColumn<QByteArray>("codecName");
    QTest::addColumn<int>("rate");
    QTest::addColumn<int>("channels");
    for (const char* name : {"s8", "s16le", "s16be", "s24le", "s24be", "s32le", "s32be", "u8", "u16le", "u16be",
                             "u24le", "u24be", "u32le", "u32be", "f32le", "f32be", "f64le", "f64be"}) {
        QTest::newRow(name) << QByteArray("pcm_") + name << 44100 << 2;
    }
    QTest::newRow("PCM") << QByteArray("pcm_s16le") << 44100 << 2;
    QTest::newRow("al") << QByteArray("pcm_alaw") << 8000 << 1;
    QTest::newRow("alaw") << QByteArray("pcm_alaw") << 8000 << 1;
    QTest::newRow("ul") << QByteArray("pcm_mulaw") << 8000 << 1;
    QTest::newRow("ulaw") << QByteArray("pcm_mulaw") << 8000 << 1;
    QTest::newRow("mulaw") << QByteArray("pcm_mulaw") << 8000 << 1;
}

void SoundFileTest::bareSamplesAreReadByTheirExtension()
{
    QFETCH(const QByteArray, codecName);
    QFETCH(const int, rate);
    QFETCH(const int, channels);
    const QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("tone.") + QLatin1StringView(QTest::currentDataTag()));
    QVERIFY(decoding::isOwnFormat(path));
    QVERIFY(writeBareTone(path, codecName, rate, channels, 0.5));

    const auto file = SoundFile::open(path);
    QVERIFY2(file, qPrintable(file ? QString() : file.failure().detail));
    SoundFile& sound = *file.value();
    QCOMPARE(sound.sampleRateHz(), rate);
    QCOMPARE(sound.channels(), channels);
    QVERIFY2(std::abs(sound.durationSeconds() - 0.5) < 0.01, qPrintable(QString::number(sound.durationSeconds())));
    const std::vector<float> samples = readToTheEnd(sound);
    QCOMPARE(samples.size(), static_cast<std::size_t>(rate / 2 * channels));
    const double share = shareOf440Hz(samples, channels, rate);
    QVERIFY2(share > 0.99, qPrintable(QString::number(share)));

    QVERIFY(sound.seek(0.25));
    QCOMPARE(readToTheEnd(sound).size(), samples.size() / 2);
}

void SoundFileTest::aWavFileWithABareNameIsStillOne()
{
    const QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("tone.pcm"));
    QVERIFY(QFile::copy(sample("rare/float16.wav"), path));
    const auto file = SoundFile::open(path);
    QVERIFY(file);
    QCOMPARE(file.value()->sampleRateHz(), 16000);
}

void SoundFileTest::tagsAndCoverAreRead_data()
{
    QTest::addColumn<bool>("hasCover");
    QTest::newRow("tagged.aiff") << true;
    QTest::newRow("tagged.wv") << false;
}

void SoundFileTest::tagsAndCoverAreRead()
{
    QFETCH(const bool, hasCover);
    SilentSystem system;
    decoding::SoundFileTagReader reader(system, system);
    const QString path = sample(QTest::currentDataTag());

    const Result<lmp::platform::TrackTags> tags = reader.read(path);
    QVERIFY(tags);
    QCOMPARE(tags.value().title, QStringLiteral("Paper boats"));
    QCOMPARE(tags.value().artist, QStringLiteral("Mara Quill"));
    QCOMPARE(tags.value().album, QStringLiteral("Evening pier"));
    QCOMPARE(tags.value().genre, QStringLiteral("Folk"));
    QCOMPARE(tags.value().modified, QFileInfo(path).lastModified());

    const std::optional<QByteArray> cover = reader.thumbnail(path);
    QCOMPARE(cover.has_value(), hasCover);
    QVERIFY(!hasCover || cover->startsWith("\x89PNG"));
}

void SoundFileTest::brokenFilesFail()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    QVERIFY(!SoundFile::open(folder.filePath(QStringLiteral("missing.ape"))));

    const auto fails = [&folder](const char* name, const QByteArray& content) {
        QFile file(folder.filePath(QLatin1StringView(name)));
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size() && (file.close(), true)
            && !SoundFile::open(file.fileName());
    };
    QVERIFY(fails("empty.ape", {}));
    QVERIFY(fails("text.wv", QByteArray("not really audio").repeated(500)));
    QFile whole(sample("fast.ape"));
    QVERIFY(whole.open(QIODevice::ReadOnly));
    QVERIFY(fails("head.ape", whole.read(60)));
}

void SoundFileTest::aCutOffFilePlaysAsFarAsItGoes()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    QFile whole(sample("normal.ape"));
    QVERIFY(whole.open(QIODevice::ReadOnly));
    QFile half(folder.filePath(QStringLiteral("half.ape")));
    QVERIFY(half.open(QIODevice::WriteOnly));
    half.write(whole.read(whole.size() * 6 / 10));
    half.close();

    const auto file = SoundFile::open(half.fileName());
    QVERIFY(file);
    const std::vector<float> samples = readToTheEnd(*file.value());
    // The first of its three frames is whole.
    QVERIFY(samples.size() >= std::size_t{9000} * 2 && samples.size() < std::size_t{RampFrames} * 2);
    QCOMPARE(firstWrongFrame({samples.begin(), samples.begin() + 18000}, 2, 0), -1);
}

// FFmpeg itself ended the whole program at some of these: see third_party/ffmpeg/patches.
void SoundFileTest::damagedFilesNeverStopTheApp()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const auto playDamaged = [&folder](const QString& name, const QByteArray& content) {
        QFile file(folder.filePath(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size()) {
            return false;
        }
        file.close();
        if (const auto sound = SoundFile::open(file.fileName())) {
            [[maybe_unused]] const std::vector<float> samples = readToTheEnd(*sound.value());
        }
        return true;
    };

    int files = 0;
    for (const char* place : {"ramp.au", "rare/court.wav"}) {
        for (const QFileInfo& entry : QFileInfo(sample(place)).dir().entryInfoList(QDir::Files)) {
            QFile whole(entry.filePath());
            QVERIFY(whole.open(QIODevice::ReadOnly));
            QByteArray content = whole.readAll();
            for (qsizetype position = 64; position < content.size(); position += 97) {
                content[position] = static_cast<char>(content[position] + position);
            }
            QVERIFY(playDamaged(entry.fileName(), content));
            ++files;
        }
    }
    QVERIFY(files > 50);

    QFile adx(sample("tone.adx"));
    QVERIFY(adx.open(QIODevice::ReadOnly));
    QByteArray badHeader = adx.readAll();
    badHeader[5] = 17;
    QVERIFY(playDamaged(QStringLiteral("header.adx"), badHeader));

    QFile vag(sample("tone.vag"));
    QVERIFY(vag.open(QIODevice::ReadOnly));
    QByteArray absurdRate = vag.readAll();
    absurdRate.replace(16, 4, QByteArray::fromHex("7ffffff1"));
    QVERIFY(playDamaged(QStringLiteral("rate.vag"), absurdRate));
}

// A file that names another one must not make the app open it.
void SoundFileTest::aPlaylistLeadsNowhere()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString song = folder.filePath(QStringLiteral("song.au"));
    QVERIFY(QFile::copy(sample("ramp.au"), song));
    const QByteArray place = song.toUtf8();
    for (const QByteArray& content : {QByteArray("ffconcat version 1.0\nfile 'song.au'\n"),
                                      QByteArray("#EXTM3U\n#EXT-X-TARGETDURATION:3\n#EXTINF:2.5,\n" + place + "\n")}) {
        QFile list(folder.filePath(QStringLiteral("list.mka")));
        QVERIFY(list.open(QIODevice::WriteOnly));
        list.write(content);
        list.close();
        QVERIFY(!SoundFile::open(list.fileName()));
    }
}

void SoundFileTest::extensionsAreKnownInAnyCase()
{
    QVERIFY(decoding::isOwnFormat(QStringLiteral("C:/Music/One.two.APE")));
    QVERIFY(decoding::isOwnFormat(QStringLiteral("song.dsf")));
    QVERIFY(!decoding::isOwnFormat(QStringLiteral("song.flac")));
    QVERIFY(!decoding::isOwnFormat(QStringLiteral("ape")));

    // Downloaded songs, which Windows plays.
    QVERIFY(!decoding::isOwnFormat(QStringLiteral("song.webm")));

    QStringList unique = decoding::ownExtensions() + decoding::videoExtensions();
    QCOMPARE(unique.removeDuplicates(), 0);
}

void SoundFileTest::theSystemReadsItsOwnFormats()
{
    SilentSystem system;
    system.duration = 1.5;
    decoding::SoundFileTagReader reader(system, system);
    const QString ogg = sample("tone.ogg");
    QCOMPARE(reader.read(ogg).value().title, QStringLiteral("From the system"));
    QCOMPARE(reader.thumbnail(ogg), QByteArray("system"));

    // It found no length: it has no decoder for the file.
    system.duration = 0;
    const Result<lmp::platform::TrackTags> tags = reader.read(ogg);
    QVERIFY(tags);
    QVERIFY(tags.value().title.isEmpty());
    QVERIFY(tags.value().durationSeconds > 1.4);
}

void SoundFileTest::loudnessIsMeasuredWhereTheSystemCanNot()
{
    SilentSystem system;
    const decoding::SoundFileLoudnessReader reader(system);
    // Both channels carry a sine of half of full scale, which is 6 LU below full.
    for (const char* name : {"tone.dts", "tone.ogg"}) {
        const Result<double> loudness = reader.measure(sample(name), {});
        QVERIFY(loudness);
        QVERIFY2(loudness.value() > -8 && loudness.value() < -5, qPrintable(QString::number(loudness.value())));
    }

    std::stop_source stop;
    stop.request_stop();
    QCOMPARE(reader.measure(sample("tone.dts"), stop.get_token()).failure().kind, FailureKind::Cancelled);

    // Silence isn't a missing decoder.
    system.failure = FailureKind::NotFound;
    QCOMPARE(reader.measure(sample("tone.ogg"), {}).failure().kind, FailureKind::NotFound);
}

QTEST_GUILESS_MAIN(SoundFileTest)
#include "tst_sound_file.moc"
