#pragma once

#include "platform/IShellThumbnail.h"
#include "platform/ITagReader.h"

namespace lmp::core::decoding {

// Reads the tags, dates and cover of the files the app decodes itself, and
// leaves the others to the system. A file the system finds no length for is
// read here too: that system has no decoder for it.
class SoundFileTagReader final : public platform::ITagReader, public platform::IShellThumbnail {
public:
    // Both outlive this.
    SoundFileTagReader(platform::ITagReader& systemTags, platform::IShellThumbnail& systemThumbnails);

    [[nodiscard]] Result<platform::TrackTags> read(const QString& filePath) override;
    [[nodiscard]] std::optional<QByteArray> thumbnail(const QString& filePath) override;

private:
    platform::ITagReader& m_systemTags;
    platform::IShellThumbnail& m_systemThumbnails;
};

} // namespace lmp::core::decoding
