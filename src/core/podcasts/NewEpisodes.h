#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QDateTime>
#include <QFuture>
#include <QList>
#include <QObject>
#include <QStringList>

#include <chrono>
#include <functional>
#include <memory>

namespace lmp::core::podcasts {

class FollowedPodcasts;

// The newest episodes of the followed podcasts, the newest first.
//
// A source that knows them is asked at once; for any other the pages of the
// podcasts are read one after another, as an addon may fetch each from a slow
// site.
//
// GUI thread only, where futures finish.
class NewEpisodes final : public QObject {
    Q_OBJECT

public:
    using Episodes = Result<QList<Track>>;
    using Page = Result<catalog::Detail>;

    struct Dependencies {
        const FollowedPodcasts& followed;
        // Whether the source in use knows them itself.
        std::function<bool()> sourceKnows;
        std::function<QFuture<Episodes>()> fromSource;
        std::function<QFuture<Page>(const account::LibraryArtistIdentity& podcast)> page;
        // The system's when none is given.
        std::function<QDateTime()> now = {};
    };

    static constexpr std::chrono::minutes FreshFor{30};
    // Only these many podcasts are read, those followed last.
    static constexpr qsizetype MaxPagesRead = 12;
    static constexpr qsizetype MaxPerPodcast = 5;
    static constexpr qsizetype MaxEpisodes = 60;
    static constexpr int MaxAgeDays = 60;

    // Everything in `dependencies` outlives this.
    explicit NewEpisodes(Dependencies dependencies, QObject* parent = nullptr);

    // The answer is kept for FreshFor, as long as the same podcasts are followed.
    [[nodiscard]] QFuture<Episodes> latest();

private:
    struct Reading {
        QList<catalog::CatalogItem> left;
        QList<Track> episodes;
        bool isAnyRead = false;
    };

    [[nodiscard]] QFuture<Episodes> readPages(std::shared_ptr<Reading> reading);
    [[nodiscard]] QList<Track> recentOf(const QList<Track>& episodes) const;

    Dependencies m_deps;
    QStringList m_askedFor;
    QDateTime m_askedAt;
    QFuture<Episodes> m_answer;
};

} // namespace lmp::core::podcasts
