#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/db/PodcastRepository.h"

#include <QByteArray>
#include <QFuture>
#include <QObject>
#include <QString>

#include <cstdint>
#include <functional>

namespace lmp::core::podcasts {

class EpisodePlaces;
class FollowedPodcasts;

// Keeps the followed podcasts and the places in episodes the same on all the
// devices of an account of the built-in service: what the listener does here
// is sent, and refresh() takes in what they did elsewhere.
//
// GUI thread only, where futures finish.
class PodcastAccountSync final : public QObject {
    Q_OBJECT

public:
    using Answer = Result<QByteArray>;

    struct Dependencies {
        FollowedPodcasts& followed;
        EpisodePlaces& places;
        // Whether such an account is in use.
        std::function<bool()> isInUse;
        std::function<QFuture<Answer>()> library;
        std::function<QFuture<Answer>(const QString& id, const QByteArray& jsonBody)> follow;
        std::function<QFuture<Answer>(const QString& id)> unfollow;
        std::function<QFuture<Answer>(const QString& id, const QByteArray& jsonBody)> savePlace;
    };

    // Everything in `dependencies` outlives this.
    explicit PodcastAccountSync(Dependencies dependencies, QObject* parent = nullptr);

    // Asks what the account has now.
    void refresh();

signals:
    // The account refused to follow a podcast, or to stop: it is as before.
    void followFailed();

private:
    void sendFollowed(const catalog::CatalogItem& podcast, bool isFollowed);
    void sendPlace(const db::HeardEpisode& heard);
    void takeInLibrary(const QByteArray& payload);

    Dependencies m_deps;
    // Counts what was followed here: an answer to an older question would undo it.
    std::uint64_t m_changes = 0;
};

} // namespace lmp::core::podcasts
