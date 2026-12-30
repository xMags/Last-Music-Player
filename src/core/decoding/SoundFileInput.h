#pragma once

// Internal to src/core/decoding.

#include <QByteArray>
#include <QFile>
#include <QString>

#include "core/decoding/FfmpegHandles.h"

namespace lmp::core::decoding {

// A music file opened by FFmpeg, and the stream with its sound. FFmpeg reads
// through the open file only, so nothing inside it can name another one.
class SoundFileInput {
public:
    explicit SoundFileInput(const QString& filePath);

    SoundFileInput(const SoundFileInput&) = delete;
    SoundFileInput& operator=(const SoundFileInput&) = delete;

    // Empty when a file with sound is open; otherwise why not, for logs.
    [[nodiscard]] const QString& problem() const { return m_problem; }
    // Only without a problem.
    [[nodiscard]] AVFormatContext& format() const { return *m_format; }
    [[nodiscard]] AVStream& sound() const { return *m_sound; }
    [[nodiscard]] const AVCodec& codec() const { return *m_codec; }
    // The first bytes of the file.
    [[nodiscard]] const QByteArray& head() const { return m_head; }

private:
    void open();

    // Destroyed in reverse: the format reads through the I/O, and that the file.
    QFile m_file;
    QByteArray m_head;
    IoContextHandle m_io;
    FormatContextHandle m_format;
    AVStream* m_sound = nullptr;
    const AVCodec* m_codec = nullptr;
    QString m_problem;
};

// FFmpeg's words for one of its error codes.
[[nodiscard]] QString describeError(int code);

} // namespace lmp::core::decoding
