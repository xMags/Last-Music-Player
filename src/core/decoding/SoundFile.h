#pragma once

#include <QByteArray>
#include <QString>

#include <memory>
#include <optional>
#include <vector>

#include "core/async/Result.h"
#include "platform/AudioFormat.h"

namespace lmp::core::decoding {

// A stretch of decoded sound: samples from -1 to 1, the channels taking turns.
struct SoundBlock {
    double startSeconds = 0;
    std::vector<float> samples;
};

// What the file says about its song. Empty where it says nothing.
struct SongTags {
    QString title;
    QString artist;
    QString album;
    QString genre;
};

// Opens and decodes a music file with FFmpeg, whatever it is. Only the file
// itself is read: nothing in it can lead to another file or an address.
//
// The sound comes out in one shape from start to end: mono or stereo (more
// channels are mixed down), at the file's own sample rate up to 192 kHz.
//
// Blocking file reads and decoding: keep it off the GUI thread, and use one
// object from one thread at a time.
class SoundFile {
public:
    // Fails when the file cannot be read or holds no sound that can be decoded.
    [[nodiscard]] static Result<std::unique_ptr<SoundFile>> open(const QString& filePath);
    ~SoundFile();

    SoundFile(const SoundFile&) = delete;
    SoundFile& operator=(const SoundFile&) = delete;

    // How the sound is stored in the file.
    [[nodiscard]] const platform::AudioFormat& storedFormat() const;
    [[nodiscard]] const SongTags& tags() const;
    // The front cover as it is stored, else any other picture; may be empty.
    [[nodiscard]] QByteArray cover() const;
    [[nodiscard]] double durationSeconds() const;

    // The shape of what read() gives.
    [[nodiscard]] int sampleRateHz() const;
    [[nodiscard]] int channels() const;

    // The next stretch; nothing at the end. Damaged parts are left out.
    [[nodiscard]] std::optional<SoundBlock> read();
    // read() goes on from exactly here. False when the file could not be read again.
    [[nodiscard]] bool seek(double seconds);

private:
    class Decoder;

    explicit SoundFile(std::unique_ptr<Decoder> decoder);

    std::unique_ptr<Decoder> m_decoder;
};

} // namespace lmp::core::decoding
