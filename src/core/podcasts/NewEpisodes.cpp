#include "core/podcasts/NewEpisodes.h"

#include "core/podcasts/FollowedPodcasts.h"

#include <QDate>

#include <algorithm>
#include <utility>

namespace lmp::core::podcasts {

NewEpisodes::NewEpisodes(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    if (!m_deps.now) {
        m_deps.now = [] { return QDateTime::currentDateTimeUtc(); };
    }
}

QFuture<NewEpisodes::Episodes> NewEpisodes::latest()
{
    const QList<catalog::CatalogItem> podcasts = m_deps.followed.podcasts();
    if (podcasts.isEmpty()) {
        return QtFuture::makeReadyValueFuture(Episodes(QList<Track>()));
    }
    QStringList urls;
    for (const catalog::CatalogItem& podcast : podcasts) {
        urls.append(podcast.sourceUrl);
    }
    urls.sort();

    const bool hasFailed = m_answer.isValid() && m_answer.isFinished() && !m_answer.result();
    const bool isFresh = m_askedAt.isValid() && m_askedAt.addDuration(FreshFor) > m_deps.now();
    if (isFresh && !hasFailed && urls == m_askedFor) {
        return m_answer;
    }
    m_askedFor = urls;
    m_askedAt = m_deps.now();
    m_answer = m_deps.sourceKnows()
        ? m_deps.fromSource()
        : readPages(std::make_shared<Reading>(Reading{.left = podcasts.mid(0, MaxPagesRead)}));
    return m_answer;
}

QFuture<NewEpisodes::Episodes> NewEpisodes::readPages(std::shared_ptr<Reading> reading)
{
    if (reading->left.isEmpty()) {
        if (!reading->isAnyRead) {
            return QtFuture::makeReadyValueFuture(
                Episodes(Failure::of(FailureKind::NotAvailable, QStringLiteral("no podcast page could be read"))));
        }
        // The dates are all "yyyy-MM-dd".
        std::ranges::stable_sort(reading->episodes, std::ranges::greater(), &Track::dateAdded);
        return QtFuture::makeReadyValueFuture(Episodes(reading->episodes.mid(0, MaxEpisodes)));
    }
    const catalog::CatalogItem podcast = reading->left.takeFirst();
    return m_deps.page(podcast.collectionTarget.value_or(account::LibraryArtistIdentity{}))
        .then(this,
              [this, reading](const Page& page) {
                  if (page) {
                      reading->isAnyRead = true;
                      reading->episodes += recentOf(page.value().tracks);
                  }
                  return readPages(reading);
              })
        .unwrap();
}

QList<Track> NewEpisodes::recentOf(const QList<Track>& episodes) const
{
    const QDate oldest = m_deps.now().date().addDays(-MaxAgeDays);
    QList<Track> recent;
    for (const Track& episode : episodes) {
        const QDate published = QDate::fromString(episode.dateAdded, Qt::ISODate);
        if (published.isValid() && published >= oldest) {
            recent.append(episode);
        }
    }
    std::ranges::stable_sort(recent, std::ranges::greater(), &Track::dateAdded);
    return recent.mid(0, MaxPerPodcast);
}

} // namespace lmp::core::podcasts
