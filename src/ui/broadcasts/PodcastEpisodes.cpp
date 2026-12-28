#include "ui/broadcasts/PodcastEpisodes.h"

#include <QSet>
#include <QString>

#include <algorithm>

namespace lmp::ui {

std::optional<PodcastEpisodes::Part> PodcastEpisodes::next() const
{
    if (m_isComplete) {
        return std::nullopt;
    }
    if (m_order == Order::NewestFirst) {
        return Part{.offset = m_readCount, .limit = PartSize};
    }
    const int end = m_total - m_readCount;
    const int offset = std::max(0, end - PartSize);
    return Part{.offset = offset, .limit = end - offset};
}

void PodcastEpisodes::add(const Part& part, const core::catalog::Detail& answer)
{
    m_total = std::max(m_total, answer.item.trackCount);
    if (m_order == Order::NewestFirst) {
        m_readCount = answer.nextOffset.value_or(part.offset + static_cast<int>(answer.tracks.size()));
        m_isComplete = !answer.nextOffset;
        append(answer.tracks);
        return;
    }
    m_readCount += part.limit;
    m_isComplete = part.offset == 0;
    QList<core::Track> oldestFirst = answer.tracks;
    std::ranges::reverse(oldestFirst);
    append(oldestFirst);
}

void PodcastEpisodes::turn()
{
    m_order = m_order == Order::NewestFirst ? Order::OldestFirst : Order::NewestFirst;
    if (m_isComplete) {
        std::ranges::reverse(m_episodes);
        return;
    }
    m_episodes.clear();
    m_readCount = 0;
}

int PodcastEpisodes::total() const
{
    const int here = static_cast<int>(m_episodes.size());
    return m_isComplete ? here : std::max(here, m_total);
}

void PodcastEpisodes::append(const QList<core::Track>& episodes)
{
    // One that came out in between moves the others on, so some come twice.
    QSet<QString> known;
    for (const core::Track& episode : m_episodes) {
        known.insert(episode.sourceUrl);
    }
    for (const core::Track& episode : episodes) {
        if (!known.contains(episode.sourceUrl)) {
            known.insert(episode.sourceUrl);
            m_episodes.append(episode);
        }
    }
}

} // namespace lmp::ui
