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
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>
#include <stop_token>
#include <vector>

#include "core/decoding/OwnFormats.h"
#include "core/decoding/SoundFile.h"
#include "core/decoding/SoundFileLoudnessReader.h"
#include "core/decoding/SoundFileTagReader.h"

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
    void tagsAndCoverAreRead_data();
    void tagsAndCoverAreRead();
    void brokenFilesFail();
    void aCutOffFilePlaysAsFarAsItGoes();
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

    QStringList unique = decoding::ownExtensions();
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
