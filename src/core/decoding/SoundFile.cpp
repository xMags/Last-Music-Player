#include "core/decoding/SoundFile.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <utility>

#include "core/decoding/FfmpegHandles.h"
#include "core/decoding/SoundFileFacts.h"
#include "core/decoding/SoundFileInput.h"

namespace lmp::core::decoding {

namespace {

constexpr int LowestRateHz = 8000;
constexpr int HighestRateHz = 192000;
// What is above this in a DSD file is noise, not music.
constexpr int DsdRateHz = 88200;
constexpr int FallbackRateHz = 44100;
constexpr int MostChannels = 2;

// A file that has only shown damage by then holds no music.
constexpr int DamagedPacketsToGiveUp = 200;
// What a file can hold: DSD counts bytes of eight samples. A damaged one can
// name any rate, and some of them keep the resampler busy forever.
constexpr int SlowestStoredRateHz = 1'000;
constexpr int FastestStoredRateHz = 6'000'000;

// Where endless music stops when it doesn't say, and how long it fades before.
constexpr double EndlessSeconds = 150.0;
constexpr double FadeSeconds = 6.0;
// No file is counted for longer than this: some never end.
constexpr double LongestCountSeconds = 24 * 3600.0;
// Many decoders need what came before to get a sound right.
constexpr double WarmUpSeconds = 0.1;
// A jump may land this far behind the wanted place before the slow, sure way is taken.
constexpr double MostSecondsPastTarget = 0.02;

[[nodiscard]] bool isSound(const AVFrame& frame)
{
    return frame.nb_samples > 0 && frame.ch_layout.nb_channels > 0 && frame.sample_rate >= SlowestStoredRateHz
        && frame.sample_rate <= FastestStoredRateHz;
}

[[nodiscard]] int outputRateFor(int rate, AVCodecID codec)
{
    if (isDsd(codec)) {
        return DsdRateHz;
    }
    if (rate < LowestRateHz) {
        return FallbackRateHz;
    }
    while (rate > HighestRateHz) {
        rate /= 2;
    }
    return rate;
}

} // namespace

class SoundFile::Decoder {
public:
    explicit Decoder(QString filePath)
        : m_filePath(std::move(filePath))
        , m_packet(av_packet_alloc())
        , m_frame(av_frame_alloc())
    {
    }

    // Empty when it is open and the first sound was decoded; otherwise why not.
    [[nodiscard]] QString open();
    [[nodiscard]] std::optional<SoundBlock> read();
    [[nodiscard]] bool seek(double seconds);

    [[nodiscard]] QByteArray cover() const { return m_input ? coverOf(*m_input) : QByteArray(); }

    platform::AudioFormat storedFormat;
    SongTags tags;
    double durationSeconds = 0;
    int sampleRateHz = 0;
    int channels = 0;

private:
    // Opens the file at its start and decodes the first sound into m_frame.
    [[nodiscard]] QString openAtStart();
    // The next sound into m_frame; false at the end.
    [[nodiscard]] bool decodeFrame();
    [[nodiscard]] bool sendPacket();
    // Where m_frame starts, by the file's own clock.
    [[nodiscard]] std::optional<double> frameClock() const;
    [[nodiscard]] double frameSeconds() const;

    // Ends music that would play on for ever. False when it is past its end.
    [[nodiscard]] bool fadeOut(SoundBlock& block) const;

    [[nodiscard]] std::vector<float> convertFrame();
    [[nodiscard]] bool prepareResampler();

    [[nodiscard]] double findDuration();
    [[nodiscard]] double countPackets() const;
    [[nodiscard]] double countFrames();

    [[nodiscard]] bool jumpNear(double seconds);
    [[nodiscard]] bool goOnFrom(double seconds);

    QString m_filePath;
    std::unique_ptr<SoundFileInput> m_input;
    CodecContextHandle m_codec;
    ResamplerHandle m_resampler;
    // What m_resampler was made for.
    int m_inputRate = 0;
    int m_inputChannels = 0;
    int m_inputSampleFormat = -1;
    PacketHandle m_packet;
    FrameHandle m_frame;

    // m_frame holds sound read() has not given yet.
    bool m_hasFrame = false;
    bool m_isDraining = false;
    bool m_isEndless = false;
    // The clock of the very first sound, which is not always 0.
    std::int64_t m_firstTimestamp = 0;
    // Where m_frame starts, in seconds.
    double m_framePosition = 0;
    // Left out at the start of m_frame's sound, after a seek into its middle.
    double m_secondsToSkip = 0;
    std::int64_t m_samplesGiven = 0;
};

QString SoundFile::Decoder::open()
{
    if (const QString problem = openAtStart(); !problem.isEmpty()) {
        return problem;
    }
    storedFormat = storedFormatOf(*m_input);
    tags = tagsOf(*m_input);
    sampleRateHz = outputRateFor(m_frame->sample_rate, m_codec->codec_id);
    channels = std::min(m_frame->ch_layout.nb_channels, MostChannels);
    m_isEndless = isEndless(*m_input);
    durationSeconds = findDuration();
    // Finding it may have read to the end.
    return m_hasFrame ? QString() : openAtStart();
}

QString SoundFile::Decoder::openAtStart()
{
    m_codec.reset();
    m_resampler.reset();
    m_hasFrame = false;
    m_isDraining = false;
    m_framePosition = 0;
    m_secondsToSkip = 0;
    m_samplesGiven = 0;

    m_input = std::make_unique<SoundFileInput>(m_filePath);
    if (!m_input->problem().isEmpty()) {
        return m_input->problem();
    }
    m_codec.reset(avcodec_alloc_context3(&m_input->codec()));
    avcodec_parameters_to_context(m_codec.get(), m_input->sound().codecpar);
    m_codec->pkt_timebase = m_input->sound().time_base;
    m_codec->thread_count = 1;
    if (m_codec->codec_id == AV_CODEC_ID_ALAC) {
        // Its last frame is as short as the song needs; FFmpeg would cut a CAF file's end once more.
        m_codec->flags2 |= AV_CODEC_FLAG2_SKIP_MANUAL;
    }
    if (const int result = avcodec_open2(m_codec.get(), &m_input->codec(), nullptr); result < 0) {
        return describeError(result);
    }
    m_hasFrame = decodeFrame();
    if (!m_hasFrame) {
        return QStringLiteral("nothing in it could be decoded");
    }
    m_firstTimestamp = m_frame->best_effort_timestamp;
    return {};
}

bool SoundFile::Decoder::decodeFrame()
{
    if (!m_codec) {
        return false; // the file could not be read again
    }
    int damagedPackets = 0;
    while (true) {
        const int result = avcodec_receive_frame(m_codec.get(), m_frame.get());
        if (result == 0 && isSound(*m_frame)) {
            return true;
        }
        if (result == 0) {
            if (++damagedPackets >= DamagedPacketsToGiveUp) {
                return false;
            }
            continue;
        }
        if (result == AVERROR_EOF) {
            return false;
        }
        if (result != AVERROR(EAGAIN) && ++damagedPackets >= DamagedPacketsToGiveUp) {
            return false;
        }
        if (m_isDraining && result != AVERROR(EAGAIN)) {
            return false;
        }
        if (!sendPacket() && ++damagedPackets >= DamagedPacketsToGiveUp) {
            return false;
        }
    }
}

bool SoundFile::Decoder::sendPacket()
{
    if (m_isDraining) {
        return false;
    }
    while (av_read_frame(&m_input->format(), m_packet.get()) >= 0) {
        if (m_packet->stream_index != m_input->sound().index) {
            av_packet_unref(m_packet.get());
            continue;
        }
        const int result = avcodec_send_packet(m_codec.get(), m_packet.get());
        av_packet_unref(m_packet.get());
        return result >= 0;
    }
    m_isDraining = true;
    return avcodec_send_packet(m_codec.get(), nullptr) >= 0;
}

std::optional<double> SoundFile::Decoder::frameClock() const
{
    if (m_frame->best_effort_timestamp == AV_NOPTS_VALUE || m_firstTimestamp == AV_NOPTS_VALUE) {
        return std::nullopt;
    }
    return static_cast<double>(m_frame->best_effort_timestamp - m_firstTimestamp)
        * av_q2d(m_input->sound().time_base);
}

double SoundFile::Decoder::frameSeconds() const
{
    return static_cast<double>(m_frame->nb_samples) / m_frame->sample_rate;
}

std::optional<SoundBlock> SoundFile::Decoder::read()
{
    while (m_hasFrame || decodeFrame()) {
        m_hasFrame = false;
        SoundBlock block{.startSeconds = static_cast<double>(m_samplesGiven) / sampleRateHz, .samples = convertFrame()};
        m_framePosition += frameSeconds();

        const auto skipped = static_cast<std::size_t>(std::llround(m_secondsToSkip * sampleRateHz)) * channels;
        m_secondsToSkip = 0;
        block.samples.erase(block.samples.begin(),
                            block.samples.begin() + static_cast<std::ptrdiff_t>(std::min(skipped, block.samples.size())));
        if (m_isEndless && !fadeOut(block)) {
            return std::nullopt;
        }
        if (!block.samples.empty()) {
            m_samplesGiven += static_cast<std::int64_t>(block.samples.size()) / channels;
            return block;
        }
    }
    return std::nullopt;
}

bool SoundFile::Decoder::fadeOut(SoundBlock& block) const
{
    const double left = durationSeconds - block.startSeconds;
    if (left <= 0) {
        return false;
    }
    if (left < FadeSeconds) {
        const auto loudness = static_cast<float>(left / FadeSeconds);
        for (float& sample : block.samples) {
            sample *= loudness;
        }
    }
    return true;
}

bool SoundFile::Decoder::prepareResampler()
{
    if (m_resampler && m_frame->sample_rate == m_inputRate && m_frame->ch_layout.nb_channels == m_inputChannels
        && m_frame->format == m_inputSampleFormat) {
        return true;
    }
    m_inputRate = m_frame->sample_rate;
    m_inputChannels = m_frame->ch_layout.nb_channels;
    m_inputSampleFormat = m_frame->format;

    // A file that does not say which speakers its channels are for means the usual ones.
    AVChannelLayout from{};
    if (m_frame->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC) {
        av_channel_layout_default(&from, m_inputChannels);
    } else if (av_channel_layout_copy(&from, &m_frame->ch_layout) < 0) {
        return false;
    }
    AVChannelLayout to{};
    av_channel_layout_default(&to, channels);

    SwrContext* resampler = nullptr;
    const int result = swr_alloc_set_opts2(&resampler, &to, AV_SAMPLE_FMT_FLT, sampleRateHz, &from,
                                           static_cast<AVSampleFormat>(m_inputSampleFormat), m_inputRate, 0, nullptr);
    av_channel_layout_uninit(&from);
    m_resampler.reset(resampler);
    if (result < 0) {
        return false;
    }
    // Many channels mixed into two stay below full scale.
    av_opt_set_double(resampler, "rematrix_maxval", 1.0, 0);
    if (swr_init(resampler) < 0) {
        m_resampler.reset();
        return false;
    }
    return true;
}

std::vector<float> SoundFile::Decoder::convertFrame()
{
    if (!prepareResampler()) {
        return {};
    }
    const int room = swr_get_out_samples(m_resampler.get(), m_frame->nb_samples);
    std::vector<float> samples(static_cast<std::size_t>(std::max(room, 0)) * channels);
    auto* out = reinterpret_cast<std::uint8_t*>(samples.data());
    const int count = swr_convert(m_resampler.get(), &out, room, m_frame->extended_data, m_frame->nb_samples);
    samples.resize(static_cast<std::size_t>(std::max(count, 0)) * channels);
    return samples;
}

double SoundFile::Decoder::findDuration()
{
    const AVFormatContext& format = m_input->format();
    const AVStream& sound = m_input->sound();
    // FFmpeg takes these numbers for 24 bits long, and they are stored in 32.
    const bool isMiscounted = sound.codecpar->codec_id == AV_CODEC_ID_PCM_F24LE;
    if (!isMiscounted && format.duration_estimation_method != AVFMT_DURATION_FROM_BITRATE) {
        if (sound.duration > 0) {
            return static_cast<double>(sound.duration) * av_q2d(sound.time_base);
        }
        if (format.duration > 0) {
            return static_cast<double>(format.duration) / AV_TIME_BASE;
        }
    }
    if (m_isEndless) {
        return EndlessSeconds;
    }
    // The file does not say, and its size tells little.
    const double counted = countPackets();
    return counted > 0 ? counted : countFrames();
}

double SoundFile::Decoder::countPackets() const
{
    const SoundFileInput input(m_filePath);
    if (!input.problem().isEmpty()) {
        return 0;
    }
    const double secondsPerTick = av_q2d(input.sound().time_base);
    std::int64_t length = 0;
    while (av_read_frame(&input.format(), m_packet.get()) >= 0) {
        const bool isSound = m_packet->stream_index == input.sound().index;
        const std::int64_t duration = m_packet->duration;
        av_packet_unref(m_packet.get());
        if (isSound && duration <= 0) {
            return 0;
        }
        length += isSound ? duration : 0;
        if (static_cast<double>(length) * secondsPerTick > LongestCountSeconds) {
            break;
        }
    }
    return static_cast<double>(length) * secondsPerTick;
}

double SoundFile::Decoder::countFrames()
{
    double seconds = 0;
    do {
        seconds += frameSeconds();
    } while (seconds < LongestCountSeconds && decodeFrame());
    m_hasFrame = false;
    return seconds;
}

bool SoundFile::Decoder::seek(double seconds)
{
    const double target = std::max(0.0, seconds);
    if (jumpNear(target) && goOnFrom(target)) {
        return true;
    }
    // Some formats can only be read from the start.
    return openAtStart().isEmpty() && goOnFrom(target);
}

// Decodes the first sound at or a little before `seconds`.
bool SoundFile::Decoder::jumpNear(double seconds)
{
    if (m_firstTimestamp == AV_NOPTS_VALUE || !m_codec) {
        return false;
    }
    const AVStream& sound = m_input->sound();
    const double start = std::max(0.0, seconds - WarmUpSeconds);
    const auto timestamp = m_firstTimestamp + static_cast<std::int64_t>(std::floor(start / av_q2d(sound.time_base)));
    if (av_seek_frame(&m_input->format(), sound.index, timestamp, AVSEEK_FLAG_BACKWARD) < 0) {
        return false;
    }
    avcodec_flush_buffers(m_codec.get());
    m_resampler.reset();
    m_isDraining = false;
    m_hasFrame = decodeFrame();
    if (!m_hasFrame) {
        return false;
    }
    const std::optional<double> clock = frameClock();
    m_framePosition = clock.value_or(0);
    return clock && *clock <= seconds + MostSecondsPastTarget;
}

// Leaves out what is before `seconds`, down to the sample.
bool SoundFile::Decoder::goOnFrom(double seconds)
{
    m_samplesGiven = std::llround(seconds * sampleRateHz);
    while (m_hasFrame && m_framePosition + frameSeconds() <= seconds) {
        m_framePosition += frameSeconds();
        m_hasFrame = decodeFrame();
    }
    m_secondsToSkip = m_hasFrame ? std::max(0.0, seconds - m_framePosition) : 0;
    return true;
}

Result<std::unique_ptr<SoundFile>> SoundFile::open(const QString& filePath)
{
    static std::once_flag quiet;
    std::call_once(quiet, []() { av_log_set_level(AV_LOG_QUIET); });

    auto decoder = std::make_unique<Decoder>(filePath);
    if (const QString problem = decoder->open(); !problem.isEmpty()) {
        return Failure::of(FailureKind::Storage, problem);
    }
    return std::unique_ptr<SoundFile>(new SoundFile(std::move(decoder)));
}

SoundFile::SoundFile(std::unique_ptr<Decoder> decoder)
    : m_decoder(std::move(decoder))
{
}

SoundFile::~SoundFile() = default;

const platform::AudioFormat& SoundFile::storedFormat() const
{
    return m_decoder->storedFormat;
}

const SongTags& SoundFile::tags() const
{
    return m_decoder->tags;
}

QByteArray SoundFile::cover() const
{
    return m_decoder->cover();
}

double SoundFile::durationSeconds() const
{
    return m_decoder->durationSeconds;
}

int SoundFile::sampleRateHz() const
{
    return m_decoder->sampleRateHz;
}

int SoundFile::channels() const
{
    return m_decoder->channels;
}

std::optional<SoundBlock> SoundFile::read()
{
    return m_decoder->read();
}

bool SoundFile::seek(double seconds)
{
    return m_decoder->seek(seconds);
}

} // namespace lmp::core::decoding
