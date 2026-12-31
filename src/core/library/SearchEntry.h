#pragma once

#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QJsonObject>
#include <QString>

#include <optional>

namespace lmp::core {

// An album, artist or playlist of the library, as its card names it.
struct LibraryPage {
    // The card's kind ("artist", "album", "playlist", "system", ...) and key.
    QString kind;
    QString key;
    QString title;
    QString subtitle;
    // What the cover's image shows, and the id of the drawing that stands in for it.
    QString artworkUrl;
    QString artworkId;

    friend bool operator==(const LibraryPage&, const LibraryPage&) = default;
};

// One line under the search box: words to search for, a song, or a page to open.
struct SearchEntry {
    enum class Kind {
        Words,
        Song,
        // An artist, album or playlist found online.
        Online,
        Library,
    };

    Kind kind = Kind::Words;
    // Words: what is searched for, and how it is shown.
    QString words;
    QString shownWords;
    Track song;
    catalog::CatalogItem item;
    LibraryPage page;

    [[nodiscard]] static SearchEntry ofWords(const QString& words, const QString& shown = {});
    [[nodiscard]] static SearchEntry ofSong(const Track& song);
    // A song's card becomes its song.
    [[nodiscard]] static SearchEntry ofItem(const catalog::CatalogItem& item);
    [[nodiscard]] static SearchEntry ofPage(const LibraryPage& page);

    // Names the entry: two with the same key stand for the same thing.
    [[nodiscard]] QString key() const;
    // It opens or plays from this PC, whatever the music source.
    [[nodiscard]] bool isOnThisPc() const;

    [[nodiscard]] QJsonObject toJson() const;
    // Nothing for an entry that could not be shown or opened.
    [[nodiscard]] static std::optional<SearchEntry> fromJson(const QJsonObject& object);

    friend bool operator==(const SearchEntry&, const SearchEntry&) = default;
};

} // namespace lmp::core
