#include "ui/tracks/TrackListModel.h"

#include "core/catalog/ServiceBroadcasts.h"
#include "core/home/PlayedWhen.h"
#include "core/net/RemoteUrlPolicy.h"

#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <utility>

#include "core/model/CatalogSourceKey.h"
#include "core/model/DisplayTitle.h"
#include "core/model/SongLength.h"
#include "core/playback/QueueLength.h"
#include "core/text/StoredTexts.h"
#include "ui/player/CoverSource.h"

namespace lmp::ui {

namespace {

[[nodiscard]] bool extends(const QList<core::Track>& tracks, const QList<core::Track>& shown)
{
    return !shown.isEmpty() && tracks.size() > shown.size()
        && std::equal(shown.cbegin(), shown.cend(), tracks.cbegin());
}

[[nodiscard]] QDateTime playedAt(const core::Track& track)
{
    return QDateTime::fromString(track.lastPlayedAt, Qt::ISODate).toLocalTime();
}

// "Today", "Yesterday", the weekday within a week, then the date.
[[nodiscard]] QString playedDayText(QDate day)
{
    constexpr int DaysOfAWeek = 7;
    if (!day.isValid()) {
        return TrackListModel::tr("Earlier");
    }
    const QDate today = QDate::currentDate();
    const qint64 daysAgo = day.daysTo(today);
    if (daysAgo <= 0) {
        return TrackListModel::tr("Today");
    }
    if (daysAgo == 1) {
        return TrackListModel::tr("Yesterday");
    }

    const QLocale language;
    if (daysAgo < DaysOfAWeek) {
        return language.standaloneDayName(day.dayOfWeek());
    }
    return language.toString(day, day.year() == today.year() ? QStringLiteral("d MMMM") : QStringLiteral("d MMMM yyyy"));
}

} // namespace

TrackListModel::TrackListModel(QObject* parent)
    : KeyedListModel(parent)
{
}

int TrackListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant TrackListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const core::Track& track = m_tracks.at(index.row());
    switch (role) {
    case TitleRole:
        return core::displayTitle(track.title);
    case ArtistRole:
        return core::text::shownText(track.artist);
    case AlbumRole:
        return core::text::shownText(core::displayAlbumTitle(track.album));
    case DurationTextRole:
        return track.unavailable ? QString() : core::songLengthText(track);
    case ArtworkUrlRole:
        return CoverSource::forLibraryTrack(track).displayUrl();
    case ArtworkIdRole:
        return CoverSource::placeholderIdFor(track);
    case LikedRole:
        return track.liked;
    case LikeableRole:
        return !core::catalog::isServiceEpisode(track);
    case PlayingRole:
        return !m_playingKey.isEmpty() && m_keys.at(index.row()) == m_playingKey;
    case UnavailableRole:
        return track.unavailable;
    case HasFileRole:
        return !track.filePath.isEmpty() && !core::net::isHttpUrl(track.filePath);
    case UnavailableReasonRole:
        return track.unavailableReason.isEmpty() ? tr("This song no longer exists.") : track.unavailableReason;
    case NumberRole:
        return index.row() + 1;
    case SourceKeyRole:
        return m_keys.at(index.row());
    case RemoteUrlRole:
        // A downloaded copy keeps the address it came from (its mark).
        return track.isRemote() || core::net::isHttpUrl(track.sourceUrl) ? track.sourceUrl : QString();
    case PlayedWhenRole:
        return core::home::relativePlayedText(track.lastPlayedAt.isEmpty() ? track.addedAt : track.lastPlayedAt,
                                              QDateTime::currentDateTimeUtc());
    case GenreRole:
        return core::text::shownText(track.genre);
    case PlayCountRole:
        return track.playCount > 0 ? QLocale().toString(track.playCount) : QString();
    case PlayedDayRole:
        return playedDayText(playedAt(track).date());
    case PlayedTimeRole:
        return QLocale::system().toString(playedAt(track).time(), QLocale::ShortFormat);
    case SelectedRole:
        return m_selected.contains(index.row());
    default:
        return {};
    }
}

QHash<int, QByteArray> TrackListModel::roleNames() const
{
    return {
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {DurationTextRole, "durationText"},
        {ArtworkUrlRole, "artworkUrl"},
        {ArtworkIdRole, "artworkId"},
        {LikedRole, "liked"},
        {PlayingRole, "playing"},
        {UnavailableRole, "unavailable"},
        {UnavailableReasonRole, "unavailableReason"},
        {HasFileRole, "hasFile"},
        {NumberRole, "number"},
        {SourceKeyRole, "sourceKey"},
        {SelectedRole, "selected"},
        {PlayedWhenRole, "playedWhen"},
        {RemoteUrlRole, "remoteUrl"},
        {LikeableRole, "likeable"},
        {GenreRole, "genre"},
        {PlayCountRole, "playCount"},
        {PlayedDayRole, "playedDay"},
        {PlayedTimeRole, "playedTime"},
    };
}

bool TrackListModel::canFetchMore(const QModelIndex& parent) const
{
    return !parent.isValid() && m_source && count() < m_total;
}

void TrackListModel::fetchMore(const QModelIndex& parent)
{
    if (canFetchMore(parent)) {
        appendPage();
    }
}

void TrackListModel::setTracks(QList<core::Track> tracks)
{
    // The same songs again (a refresh that found nothing new) keep the
    // views' rows; with nothing selected, a reset would change nothing else.
    if (!m_source && m_selected.isEmpty() && tracks == m_tracks) {
        return;
    }
    // More songs after the same ones: the rows on screen stay as they are.
    if (!m_source && m_selected.isEmpty() && extends(tracks, m_tracks)) {
        appendTracks(tracks.sliced(m_tracks.size()));
        m_total = count();
        emit countChanged();
        return;
    }
    // A list that shares nothing with the one shown is another list, drawn
    // from its start.
    if (!m_source && sharesSongs(tracks)) {
        replaceTracks(tracks, static_cast<int>(tracks.size()));
        return;
    }
    beginResetModel();
    m_source.reset();
    m_selected.clear();
    m_tracks = std::move(tracks);
    m_total = count();
    reindex();
    endResetModel();
    emit countChanged();
}

void TrackListModel::setSource(std::shared_ptr<TrackPageSource> source)
{
    // A page read again as it opens mostly finds the same songs: the rows on
    // screen, and how far they are scrolled, stay as they are.
    if (holdsSameSongs(source.get())) {
        m_source = std::move(source);
        setSelectedRows({});
        return;
    }
    beginResetModel();
    m_source = std::move(source);
    m_selected.clear();
    m_tracks.clear();
    m_total = m_source ? std::max(0, m_source->count()) : 0;
    reindex();
    endResetModel();
    if (m_source && m_total > 0) {
        appendPage();
    }
    emit countChanged();
}

void TrackListModel::updateSource(std::shared_ptr<TrackPageSource> source)
{
    if (!m_source || source == nullptr || m_tracks.isEmpty()) {
        setSource(std::move(source));
        return;
    }
    const int total = std::max(0, source->count());
    const QList<core::Track> loaded = source->page(0, std::max(count(), PageSize));
    m_source = std::move(source);
    replaceTracks(loaded, total);
}

bool TrackListModel::holdsSameSongs(TrackPageSource* source) const
{
    return m_source && source != nullptr && !m_tracks.isEmpty() && source->count() == m_total
        && source->page(0, count()) == m_tracks;
}

void TrackListModel::fetchAll()
{
    // In one read: each page sorts the whole list again, which for tens of
    // thousands of songs adds up to a minute.
    if (canFetchMore({})) {
        appendPage(m_total - count());
    }
}

QList<core::Track> TrackListModel::queueAround(int row)
{
    if (!m_source || m_total <= core::LongestQueue) {
        fetchAll();
        return m_tracks;
    }
    const auto start = static_cast<int>(core::queueStartInList(row, m_total));
    return m_source->page(start, static_cast<int>(core::LongestQueue));
}

void TrackListModel::appendPage(int size)
{
    const QList<core::Track> page = m_source->page(count(), size);
    if (page.isEmpty()) {
        // The list shrank since it was counted: stop asking.
        m_total = count();
        emit countChanged();
        return;
    }
    appendTracks(page);
    emit countChanged();
}

void TrackListModel::appendTracks(const QList<core::Track>& tracks)
{
    const int first = count();
    beginInsertRows({}, first, first + static_cast<int>(tracks.size()) - 1);
    for (const core::Track& track : tracks) {
        const QString key = core::catalogSourceKey(track);
        m_rowsByKey[key].append(static_cast<int>(m_tracks.size()));
        m_keys.append(key);
        m_tracks.append(track);
    }
    endInsertRows();
}

void TrackListModel::replaceTracks(const QList<core::Track>& tracks, int total)
{
    setSelectedRows({});
    const QList<QString> before = m_keys;
    m_total = total;
    replaceRows(m_tracks, tracks, &core::catalogSourceKey, [this] { reindex(); });
    if (m_keys != before && !m_keys.isEmpty()) {
        // The rows after one that came or went have another number.
        emit dataChanged(index(0), index(count() - 1), {NumberRole});
    }
    emit countChanged();
}

bool TrackListModel::sharesSongs(const QList<core::Track>& tracks) const
{
    return std::any_of(tracks.cbegin(), tracks.cend(), [this](const core::Track& track) {
        return m_rowsByKey.contains(core::catalogSourceKey(track));
    });
}

void TrackListModel::reindex()
{
    m_keys.clear();
    m_rowsByKey.clear();
    m_keys.reserve(m_tracks.size());
    for (int row = 0; row < count(); ++row) {
        const QString key = core::catalogSourceKey(m_tracks.at(row));
        m_keys.append(key);
        m_rowsByKey[key].append(row);
    }
}

core::Track TrackListModel::trackAt(int row) const
{
    return row >= 0 && row < count() ? m_tracks.at(row) : core::Track{};
}

void TrackListModel::setPlayingKey(const QString& sourceKey)
{
    if (sourceKey == m_playingKey) {
        return;
    }
    const QList<int> before = m_rowsByKey.value(m_playingKey);
    m_playingKey = sourceKey;
    const QList<int> after = m_rowsByKey.value(m_playingKey);
    for (const QList<int>& rows : {before, after}) {
        for (const int row : rows) {
            emit dataChanged(index(row), index(row), {PlayingRole});
        }
    }
}

void TrackListModel::setLiked(const QString& sourceKey, bool liked)
{
    for (const int row : m_rowsByKey.value(sourceKey)) {
        if (m_tracks[row].liked != liked) {
            m_tracks[row].liked = liked;
            emit dataChanged(index(row), index(row), {LikedRole});
        }
    }
}

void TrackListModel::setSelectedRows(const QList<int>& rows)
{
    QSet<int> next;
    for (const int row : rows) {
        if (row >= 0 && row < count()) {
            next.insert(row);
        }
    }
    const QSet<int> changed = (next - m_selected) + (m_selected - next);
    m_selected = std::move(next);
    for (const int row : changed) {
        emit dataChanged(index(row), index(row), {SelectedRole});
    }
}

bool TrackListModel::moveRow(int from, int to)
{
    if (from < 0 || from >= count() || to < 0 || to >= count() || canFetchMore({})) {
        return false;
    }
    if (from == to) {
        return true;
    }
    // Qt's destination is the row the moved one lands before, counted
    // before the move.
    if (!beginMoveRows({}, from, from, {}, to > from ? to + 1 : to)) {
        return false;
    }
    // A move ends the selection; every row that showed as selected is told,
    // not only those between the two places.
    const QSet<int> wasSelected = std::exchange(m_selected, {});
    m_tracks.move(from, to);
    reindex();
    endMoveRows();
    const int first = std::min(from, to);
    const int last = std::max(from, to);
    emit dataChanged(index(first), index(last), {NumberRole, SelectedRole});
    for (const int row : wasSelected) {
        // Rows outside the moved span keep their place.
        if ((row < first || row > last) && row >= 0 && row < count()) {
            emit dataChanged(index(row), index(row), {SelectedRole});
        }
    }
    return true;
}

} // namespace lmp::ui
