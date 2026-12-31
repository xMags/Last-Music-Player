#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/catalog/CatalogParser.h"

#include <QByteArray>
#include <QList>
#include <QString>

// What typing a few letters may be on its way to.
namespace lmp::core::catalog {

// A search somebody may be about to type: the words to send, and how to show them.
struct SuggestedSearch {
    QString words;
    QString shown;

    friend bool operator==(const SuggestedSearch&, const SuggestedSearch&) = default;
};

struct SearchSuggestions {
    QList<SuggestedSearch> searches;
    // Songs, each with its track, and artists, albums and playlists; best first.
    QList<CatalogItem> matches;

    friend bool operator==(const SearchSuggestions&, const SearchSuggestions&) = default;
};

// {"suggestions": [{"kind": "terms", "searchTerm", "displayTerm"}, {"kind": "topResults",
// "content": <catalogue item>}]}. What cannot be shown or opened is left out, and so is a
// search shown under the same words as an earlier one. Fails without the list.
[[nodiscard]] Result<SearchSuggestions> parseSearchSuggestions(const QByteArray& payload, const SourceTags& tags);

// The best of a full search, for when nothing is suggested: the top result, then a few
// artists, songs and albums, then the playlists, each once.
[[nodiscard]] QList<CatalogItem> bestMatches(const SearchAll& found);

} // namespace lmp::core::catalog
