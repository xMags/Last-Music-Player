#pragma once

#include <QString>

namespace lmp::core {

// What to look an album up by, from the tags of a music file.
struct AlbumLookup {
    QString artist;
    // Empty when the file names no album.
    QString album;
    // One of its songs.
    QString title;

    friend bool operator==(const AlbumLookup&, const AlbumLookup&) = default;
};

// An album that is certainly the one looked up.
struct FoundAlbum {
    QString title;
    // The address of its cover; may be empty, and may lead nowhere.
    QString coverUrl;
};

} // namespace lmp::core
