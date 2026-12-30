#include "ui/library/ArtistAlbumModel.h"

#include <QHash>

#include <algorithm>
#include <utility>

#include "core/text/StoredTexts.h"
#include "ui/player/CoverSource.h"

namespace lmp::ui {

namespace {

// Folded, so albums spelt with other capitals are one; empty for none.
[[nodiscard]] QString albumKeyOf(const core::Track& song)
{
    const QString folded = song.album.trimmed().toCaseFolded();
    return folded == QLatin1StringView("unknown album") ? QString() : folded;
}

[[nodiscard]] QString infoFor(const QList<core::Track>& songs)
{
    const QString count = ArtistAlbumModel::tr("%n song(s)", nullptr, static_cast<int>(songs.size()));
    const auto tagged = std::find_if(songs.cbegin(), songs.cend(),
                                     [](const core::Track& song) { return !song.genre.trimmed().isEmpty(); });
    return tagged == songs.cend() ? count : core::text::shownText(tagged->genre) + QStringLiteral(" · ") + count;
}

// The song whose cover stands for the album.
[[nodiscard]] core::Track coverSong(const QList<core::Track>& songs)
{
    const auto pictured = std::find_if(songs.cbegin(), songs.cend(),
                                       [](const core::Track& song) { return !song.artworkUrl.isEmpty(); });
    return pictured == songs.cend() ? songs.value(0) : *pictured;
}

} // namespace

ArtistAlbumModel::ArtistAlbumModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int ArtistAlbumModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant ArtistAlbumModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Album& album = m_albums.at(static_cast<std::size_t>(index.row()));
    switch (role) {
    case AlbumKeyRole:
        return album.key;
    case TitleRole:
        return album.title;
    case InfoRole:
        return infoFor(album.tracks);
    case ArtworkUrlRole:
        return CoverSource::forLibraryTrack(coverSong(album.tracks)).displayUrl();
    case ArtworkIdRole:
        return album.title;
    case SongsRole:
        return QVariant::fromValue(album.songs.get());
    case DownloadableRole:
        return std::any_of(album.tracks.cbegin(), album.tracks.cend(),
                           [](const core::Track& song) { return song.isDownloadable(); });
    default:
        return {};
    }
}

QHash<int, QByteArray> ArtistAlbumModel::roleNames() const
{
    return {{AlbumKeyRole, "albumKey"},     {TitleRole, "title"},         {InfoRole, "info"},
            {ArtworkUrlRole, "artworkUrl"}, {ArtworkIdRole, "artworkId"}, {SongsRole, "songs"},
            {DownloadableRole, "downloadable"}};
}

TrackListModel* ArtistAlbumModel::songsAt(int row) const
{
    return row >= 0 && row < count() ? m_albums.at(static_cast<std::size_t>(row)).songs.get() : nullptr;
}

std::vector<ArtistAlbumModel::Album> ArtistAlbumModel::albumsOf(const QList<core::Track>& songs)
{
    std::vector<Album> albums;
    QHash<QString, std::size_t> rows;
    QList<core::Track> withoutAlbum;
    for (const core::Track& song : songs) {
        const QString key = albumKeyOf(song);
        if (key.isEmpty()) {
            withoutAlbum.append(song);
            continue;
        }
        const auto known = rows.constFind(key);
        if (known != rows.cend()) {
            albums.at(*known).tracks.append(song);
            continue;
        }
        rows.insert(key, albums.size());
        const QString title = song.album.trimmed();
        albums.push_back({.key = title, .title = title, .tracks = {song}, .songs = nullptr});
    }
    if (!withoutAlbum.isEmpty()) {
        const QString title = albums.empty() ? tr("Songs") : tr("Other songs");
        albums.push_back({.key = {}, .title = title, .tracks = withoutAlbum, .songs = nullptr});
    }
    return albums;
}

bool ArtistAlbumModel::hasSameAlbums(const std::vector<Album>& albums) const
{
    return std::equal(m_albums.cbegin(), m_albums.cend(), albums.cbegin(), albums.cend(),
                      [](const Album& a, const Album& b) { return a.key == b.key && a.title == b.title; });
}

void ArtistAlbumModel::setSongs(const QList<core::Track>& songs)
{
    std::vector<Album> albums = albumsOf(songs);
    if (!m_albums.empty() && hasSameAlbums(albums)) {
        for (std::size_t row = 0; row < albums.size(); ++row) {
            m_albums.at(row).tracks = albums.at(row).tracks;
            m_albums.at(row).songs->setTracks(std::move(albums.at(row).tracks));
        }
        emit dataChanged(index(0), index(count() - 1));
        return;
    }

    for (Album& album : albums) {
        album.songs = std::make_unique<TrackListModel>();
        album.songs->setTracks(album.tracks);
    }
    beginResetModel();
    // The rows on show still read the lists they had until they are gone.
    for (Album& album : m_albums) {
        album.songs.release()->deleteLater();
    }
    m_albums = std::move(albums);
    endResetModel();
    emit countChanged();
}

void ArtistAlbumModel::setPlayingKey(const QString& sourceKey)
{
    for (const Album& album : m_albums) {
        album.songs->setPlayingKey(sourceKey);
    }
}

void ArtistAlbumModel::setLiked(const QString& sourceKey, bool liked)
{
    for (const Album& album : m_albums) {
        album.songs->setLiked(sourceKey, liked);
    }
}

} // namespace lmp::ui
