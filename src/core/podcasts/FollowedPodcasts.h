#pragma once

#include "core/catalog/CatalogModels.h"
#include "core/db/PodcastRepository.h"

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::core {
class UserDataOperationGate;
}

namespace lmp::core::podcasts {

// The podcasts the listener follows, for the source in use: each account has
// its own, and so have the addons.
//
// GUI thread only (the database's owner).
class FollowedPodcasts final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        db::PodcastRepository& repository;
        UserDataOperationGate& gate;
        // The id of the account in use; empty while the addons are.
        std::function<QString()> account;
        // The system's when none is given.
        std::function<QDateTime()> now = {};
    };

    // Everything in `dependencies` outlives this.
    explicit FollowedPodcasts(Dependencies dependencies, QObject* parent = nullptr);

    // The one followed last first.
    [[nodiscard]] QList<catalog::CatalogItem> podcasts() const;
    // `podcastUrl` is the sourceUrl of its card.
    [[nodiscard]] bool isFollowed(const QString& podcastUrl) const;

    // False when nothing changed.
    bool setFollowed(const catalog::CatalogItem& podcast, bool isFollowed);
    // Undoes setFollowed(podcast, isFollowed), which the account refused.
    void takeBack(const catalog::CatalogItem& podcast, bool isFollowed);
    // Follows exactly these, as the account says.
    void takeIn(const QList<db::FollowedPodcast>& followed);

signals:
    void changed();
    // The listener asked for it on this PC (not after takeIn or takeBack).
    void toggled(const lmp::core::catalog::CatalogItem& podcast, bool isFollowed);

private:
    bool change(const catalog::CatalogItem& podcast, bool isFollowed);

    Dependencies m_deps;
};

} // namespace lmp::core::podcasts
