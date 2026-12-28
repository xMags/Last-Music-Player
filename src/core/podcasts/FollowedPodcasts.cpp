#include "core/podcasts/FollowedPodcasts.h"

#include "core/library/UserDataOperationGate.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace lmp::core::podcasts {

FollowedPodcasts::FollowedPodcasts(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    if (!m_deps.now) {
        m_deps.now = [] { return QDateTime::currentDateTimeUtc(); };
    }
}

QList<catalog::CatalogItem> FollowedPodcasts::podcasts() const
{
    QList<catalog::CatalogItem> podcasts;
    for (const db::FollowedPodcast& followed : m_deps.repository.followed(m_deps.account())) {
        podcasts.append(followed.podcast);
    }
    return podcasts;
}

bool FollowedPodcasts::isFollowed(const QString& podcastUrl) const
{
    return std::ranges::any_of(podcasts(), [&podcastUrl](const catalog::CatalogItem& podcast) {
        return podcast.sourceUrl == podcastUrl;
    });
}

bool FollowedPodcasts::setFollowed(const catalog::CatalogItem& podcast, bool isFollowed)
{
    if (!change(podcast, isFollowed)) {
        return false;
    }
    emit toggled(podcast, isFollowed);
    return true;
}

void FollowedPodcasts::takeBack(const catalog::CatalogItem& podcast, bool isFollowed)
{
    (void)change(podcast, !isFollowed);
}

bool FollowedPodcasts::change(const catalog::CatalogItem& podcast, bool isFollowed)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease || podcast.sourceUrl.isEmpty() || podcast.title.isEmpty()
        || this->isFollowed(podcast.sourceUrl) == isFollowed) {
        return false;
    }
    const QString account = m_deps.account();
    const Result<void> done = isFollowed
        ? m_deps.repository.follow(account, {.podcast = podcast, .followedAt = m_deps.now()})
        : m_deps.repository.unfollow(account, podcast.sourceUrl);
    if (!done) {
        return false;
    }
    emit changed();
    return true;
}

void FollowedPodcasts::takeIn(const QList<db::FollowedPodcast>& followed)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    const QString account = m_deps.account();
    if (!lease || m_deps.repository.followed(account) == followed) {
        return;
    }
    if (m_deps.repository.replaceFollowed(account, followed)) {
        emit changed();
    }
}

} // namespace lmp::core::podcasts
