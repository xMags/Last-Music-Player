#include "ui/broadcasts/EpisodeListModel.h"

#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "core/podcasts/EpisodePlaces.h"
#include "ui/broadcasts/EpisodeText.h"
#include "ui/player/CoverSource.h"

#include <QDate>

#include <optional>

namespace lmp::ui {

EpisodeListModel::EpisodeListModel(const core::podcasts::EpisodePlaces& places, const core::PlayerController& player,
                                   QObject* parent)
    : KeyedListModel(parent)
    , m_places(places)
    , m_player(player)
{
    connect(&places, &core::podcasts::EpisodePlaces::changed, this, &EpisodeListModel::refresh);
    connect(&player, &core::PlayerController::currentTrackChanged, this, &EpisodeListModel::refresh);
    connect(&player, &core::PlayerController::stateChanged, this, &EpisodeListModel::refresh);
    // Paused, or asked to play again, while it is still loading.
    connect(&player, &core::PlayerController::waitingForSoundChanged, this, &EpisodeListModel::refresh);
}

QList<core::Track> EpisodeListModel::episodes() const
{
    QList<core::Track> episodes;
    episodes.reserve(m_rows.size());
    for (const Row& row : m_rows) {
        episodes.append(row.episode);
    }
    return episodes;
}

void EpisodeListModel::setEpisodes(const QList<core::Track>& episodes)
{
    const qsizetype before = m_rows.size();
    show(episodes);
    if (m_rows.size() != before) {
        emit countChanged();
    }
}

void EpisodeListModel::refresh()
{
    if (!m_rows.isEmpty()) {
        show(episodes());
    }
}

void EpisodeListModel::show(const QList<core::Track>& episodes)
{
    const QHash<QString, core::podcasts::EpisodePlace> places = m_places.byUrl();
    const std::optional<core::Track>& current = m_player.currentTrack();
    const QString currentKey = current ? core::catalogSourceKey(*current) : QString();
    QList<Row> rows;
    rows.reserve(episodes.size());
    for (const core::Track& episode : episodes) {
        const bool isCurrent = current && core::catalogSourceKey(episode) == currentKey;
        rows.append({.episode = episode,
                     .place = places.value(episode.sourceUrl),
                     .isCurrent = isCurrent,
                     .isPlaying = isCurrent && m_player.playingOrStarting()});
    }
    replaceRows(m_rows, rows, [](const Row& row) { return core::catalogSourceKey(row.episode); });
}

int EpisodeListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant EpisodeListModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Row& row = m_rows.at(index.row());
    const core::Track& episode = row.episode;
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole:
        return episode.title;
    case PodcastRole:
        return episode.artist;
    case NotesRole:
        return episode.notes;
    case NotesLineRole:
        return episode.notes.simplified();
    case ArtworkUrlRole:
        return CoverSource::forTrack(episode).displayUrl();
    case ArtworkIdRole:
        return CoverSource::placeholderIdFor(episode);
    case DateTextRole:
        return EpisodeText::date(episode.dateAdded, QDate::currentDate());
    case TimeTextRole:
        return timeText(row);
    case ProgressRole:
        return core::podcasts::heardShare(row.place, episode.durationSeconds);
    case StartedRole:
        return core::podcasts::isStarted(row.place);
    case PlayedRole:
        return row.place.isFinished;
    case CurrentRole:
        return row.isCurrent;
    case PlayingRole:
        return row.isPlaying;
    case RemoteUrlRole:
        return episode.sourceUrl;
    default:
        return {};
    }
}

QString EpisodeListModel::timeText(const Row& row)
{
    if (row.place.isFinished) {
        return EpisodeText::played();
    }
    const double seconds = core::podcasts::secondsLeft(row.place, row.episode.durationSeconds);
    return core::podcasts::isStarted(row.place) ? EpisodeText::left(seconds) : EpisodeText::length(seconds);
}

QHash<int, QByteArray> EpisodeListModel::roleNames() const
{
    return {{TitleRole, "title"},         {PodcastRole, "podcast"},     {NotesRole, "notes"},
            {ArtworkUrlRole, "artworkUrl"}, {ArtworkIdRole, "artworkId"}, {DateTextRole, "dateText"},
            {TimeTextRole, "timeText"},   {ProgressRole, "progress"},   {StartedRole, "started"},
            {PlayedRole, "played"},       {CurrentRole, "current"},     {PlayingRole, "playing"},
            {RemoteUrlRole, "remoteUrl"}, {NotesLineRole, "notesLine"}};
}

} // namespace lmp::ui
