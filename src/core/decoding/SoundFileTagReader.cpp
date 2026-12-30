#include "core/decoding/SoundFileTagReader.h"

#include <QFileInfo>

#include <memory>
#include <utility>

#include "core/decoding/OwnFormats.h"
#include "core/decoding/SoundFile.h"

namespace lmp::core::decoding {

namespace {

[[nodiscard]] Result<platform::TrackTags> readFromFile(const QString& filePath)
{
    const Result<std::unique_ptr<SoundFile>> file = SoundFile::open(filePath);
    if (!file) {
        return file.failure();
    }
    const SongTags& song = file.value()->tags();
    const QFileInfo info(filePath);
    return platform::TrackTags{.title = song.title,
                               .artist = song.artist,
                               .album = song.album,
                               .genre = song.genre,
                               .durationSeconds = file.value()->durationSeconds(),
                               .created = info.birthTime(),
                               .modified = info.lastModified()};
}

} // namespace

SoundFileTagReader::SoundFileTagReader(platform::ITagReader& systemTags, platform::IShellThumbnail& systemThumbnails)
    : m_systemTags(systemTags)
    , m_systemThumbnails(systemThumbnails)
{
}

Result<platform::TrackTags> SoundFileTagReader::read(const QString& filePath)
{
    if (isOwnFormat(filePath)) {
        return readFromFile(filePath);
    }
    Result<platform::TrackTags> bySystem = m_systemTags.read(filePath);
    if (!bySystem || bySystem.value().durationSeconds > 0) {
        return bySystem;
    }
    Result<platform::TrackTags> byFile = readFromFile(filePath);
    return byFile ? std::move(byFile) : std::move(bySystem);
}

std::optional<QByteArray> SoundFileTagReader::thumbnail(const QString& filePath)
{
    if (!isOwnFormat(filePath)) {
        return m_systemThumbnails.thumbnail(filePath);
    }
    const Result<std::unique_ptr<SoundFile>> file = SoundFile::open(filePath);
    QByteArray cover = file ? file.value()->cover() : QByteArray();
    return cover.isEmpty() ? std::nullopt : std::optional(std::move(cover));
}

} // namespace lmp::core::decoding
