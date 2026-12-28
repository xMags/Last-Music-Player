#include "ui/broadcasts/PodcastTopicViewModel.h"

#include "ui/broadcasts/EpisodeText.h"
#include "ui/images/ArtworkList.h"
#include "ui/navigation/Navigator.h"

#include <utility>

namespace lmp::ui {

PodcastTopicViewModel::PodcastTopicViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
{
    connect(&m_parts.navigator, &Navigator::currentChanged, this, &PodcastTopicViewModel::followNavigator);
}

QString PodcastTopicViewModel::title() const
{
    return EpisodeText::topic(m_topic);
}

QString PodcastTopicViewModel::tileObject() const
{
    return ArtworkList::shared().topicObjectFor(m_topic.id);
}

QColor PodcastTopicViewModel::tileColor() const
{
    return ArtworkList::shared().coloursOf(tileObject()).edge;
}

void PodcastTopicViewModel::followNavigator()
{
    const Route& route = m_parts.navigator.current();
    if (route.kind() != Route::Kind::PodcastTopic) {
        return;
    }

    const core::catalog::PodcastTopic topic{route.param(QStringLiteral("id")), route.param(QStringLiteral("name"))};
    if (std::exchange(m_topic, topic) != topic) {
        m_podcasts.setItems({});
    }
    refresh();
}

void PodcastTopicViewModel::refresh()
{
    if (m_parts.navigator.current().kind() != Route::Kind::PodcastTopic) {
        return;
    }

    core::catalog::BroadcastSource& source = m_parts.broadcasts();
    if (std::exchange(m_source, &source) != &source) {
        m_podcasts.setItems({});
    }
    m_isAsking = true;
    m_error.clear();
    emit changed();

    using Answer = core::catalog::BroadcastSource::PopularPodcasts;
    source.popularPodcasts(m_parts.country(), m_topic.id)
        .then(this, [this, request = ++m_request](const Answer& answer) {
            if (request == m_request) {
                take(answer);
            }
        });
}

void PodcastTopicViewModel::take(const core::catalog::BroadcastSource::PopularPodcasts& answer)
{
    m_isAsking = false;
    if (!answer) {
        takeFailure(answer.failure());
        return;
    }

    const bool isArriving = m_podcasts.count() == 0 && !answer.value().podcasts.isEmpty();
    m_podcasts.setItems(answer.value().podcasts);
    m_error = tr("No podcasts here yet.");
    m_canRetry = false;
    emit changed();
    if (isArriving) {
        emit arrived();
    }
}

void PodcastTopicViewModel::takeFailure(const core::Failure& failure)
{
    m_error = tr("The podcasts could not be loaded.");
    // The account's plan leaves podcasts out: asking again changes nothing.
    m_canRetry = failure.kind != core::FailureKind::Forbidden;
    emit changed();
}

} // namespace lmp::ui
