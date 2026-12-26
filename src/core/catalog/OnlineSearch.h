#pragma once

#include "core/catalog/CatalogModels.h"
#include "core/catalog/CatalogParser.h"
#include "core/model/Track.h"

#include <QList>
#include <QString>

#include <functional>

namespace lmp::core::catalog {

// How far one part of a search or a page is.
enum class Progress {
    // Still being asked for.
    Waiting,
    Done,
    // The service did not answer; asking again may work.
    Failed,
};

struct OnlineResults {
    // Everything found so far. Later results come after earlier ones, which
    // keep their places.
    SearchAll found;
    // Shown apart from the songs.
    QList<Track> videos;
    QList<CatalogItem> podcasts;
    QList<Track> stations;
    Progress songs = Progress::Waiting;
    Progress artists = Progress::Waiting;
    Progress albums = Progress::Waiting;
};

// A search that answers in parts. One at a time: a newer one cancels the
// older, whose callback is never called again.
//
// GUI thread only.
class OnlineSearch {
public:
    using OnResults = std::function<void(const OnlineResults&)>;

    virtual ~OnlineSearch() = default;

    // `onResults` may be called before start() returns, and after every
    // further answer.
    virtual void start(const QString& query, OnResults onResults) = 0;
    virtual void cancel() = 0;
    // Asks for the albums again after that failed.
    virtual void retryAlbums() = 0;

protected:
    OnlineSearch() = default;
    OnlineSearch(const OnlineSearch&) = default;
    OnlineSearch& operator=(const OnlineSearch&) = default;
};

} // namespace lmp::core::catalog
