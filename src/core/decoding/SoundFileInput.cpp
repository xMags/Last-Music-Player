#include "core/decoding/SoundFileInput.h"

#include <QFileInfo>

#include <array>
#include <cstdint>

#include "core/decoding/RawSound.h"

namespace lmp::core::decoding {

namespace {

constexpr int IoBufferBytes = 64 * 1024;
constexpr int HeadBytes = 32;

int readFile(void* opaque, std::uint8_t* buffer, int size)
{
    const qint64 count = static_cast<QFile*>(opaque)->read(reinterpret_cast<char*>(buffer), size);
    if (count < 0) {
        return AVERROR(EIO);
    }
    return count == 0 ? AVERROR_EOF : static_cast<int>(count);
}

std::int64_t seekFile(void* opaque, std::int64_t offset, int whence)
{
    QFile& file = *static_cast<QFile*>(opaque);
    if ((whence & AVSEEK_SIZE) != 0) {
        return file.size();
    }
    std::int64_t target = offset;
    if ((whence & ~AVSEEK_FORCE) == SEEK_CUR) {
        target += file.pos();
    } else if ((whence & ~AVSEEK_FORCE) == SEEK_END) {
        target += file.size();
    }
    return target >= 0 && file.seek(target) ? target : AVERROR(EINVAL);
}

// The reader for bare samples, which FFmpeg has to be told about; null for
// any other file. Some with such a name are proper WAV files after all.
const AVInputFormat* rawReader(const QString& filePath, const QByteArray& head, AVDictionary** options)
{
    const std::optional<RawSound> raw = head.startsWith("RIFF") ? std::nullopt : rawSoundOf(filePath);
    if (!raw) {
        return nullptr;
    }
    av_dict_set_int(options, "sample_rate", raw->sampleRateHz, 0);
    av_dict_set(options, "ch_layout", raw->channels == 1 ? "mono" : "stereo", 0);
    return av_find_input_format(raw->format.constData());
}

} // namespace

QString describeError(int code)
{
    std::array<char, AV_ERROR_MAX_STRING_SIZE> text{};
    av_strerror(code, text.data(), text.size());
    return QString::fromUtf8(text.data());
}

SoundFileInput::SoundFileInput(const QString& filePath)
    : m_file(filePath)
{
    open();
}

void SoundFileInput::open()
{
    if (!m_file.open(QIODevice::ReadOnly)) {
        m_problem = m_file.errorString();
        return;
    }
    m_head = m_file.peek(HeadBytes);
    auto* buffer = static_cast<unsigned char*>(av_malloc(IoBufferBytes));
    m_io.reset(avio_alloc_context(buffer, IoBufferBytes, 0, &m_file, &readFile, nullptr, &seekFile));
    AVFormatContext* format = avformat_alloc_context();
    format->pb = m_io.get();

    // Its name only helps to tell the format. A failure frees the context.
    const QByteArray name = QFileInfo(m_file).fileName().toUtf8();
    AVDictionary* options = nullptr;
    const AVInputFormat* reader = rawReader(m_file.fileName(), m_head, &options);
    int result = avformat_open_input(&format, name.constData(), reader, &options);
    av_dict_free(&options);
    if (result < 0) {
        m_problem = describeError(result);
        return;
    }
    m_format.reset(format);

    result = avformat_find_stream_info(format, nullptr);
    if (result < 0 && format->nb_streams == 0) {
        m_problem = describeError(result);
        return;
    }
    const int index = av_find_best_stream(format, AVMEDIA_TYPE_AUDIO, -1, -1, &m_codec, 0);
    if (index < 0 || m_codec == nullptr) {
        m_problem = index < 0 ? describeError(index) : QStringLiteral("no decoder");
        return;
    }
    for (unsigned int i = 0; i < format->nb_streams; ++i) {
        format->streams[i]->discard = static_cast<int>(i) == index ? AVDISCARD_DEFAULT : AVDISCARD_ALL;
    }
    m_sound = format->streams[index];
}

} // namespace lmp::core::decoding
