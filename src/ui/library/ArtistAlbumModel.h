#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <vector>

#include "ui/tracks/TrackListModel.h"

namespace lmp::ui {

// An artist's songs album by album, each row with a song list of its own.
//
// GUI thread only.
class ArtistAlbumModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.libraryArtist")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        // What opens the album; empty for the songs without one.
        AlbumKeyRole = Qt::UserRole + 1,
        TitleRole,
        // "Folk · 3 songs".
        InfoRole,
        ArtworkUrlRole,
        ArtworkIdRole,
        SongsRole,
        // Whether any of its songs can be kept on this PC.
        DownloadableRole,
    };
    Q_ENUM(Role)

    explicit ArtistAlbumModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_albums.size()); }
    [[nodiscard]] TrackListModel* songsAt(int row) const;

    // Shows `songs` by album, both in the order the songs come in; those without
    // an album come last. The same albums again keep their rows.
    void setSongs(const QList<core::Track>& songs);
    void setPlayingKey(const QString& sourceKey);
    void setLiked(const QString& sourceKey, bool liked);

signals:
    void countChanged();

private:
    struct Album {
        QString key;
        QString title;
        QList<core::Track> tracks;
        std::unique_ptr<TrackListModel> songs;
    };

    [[nodiscard]] static std::vector<Album> albumsOf(const QList<core::Track>& songs);
    [[nodiscard]] bool hasSameAlbums(const std::vector<Album>& albums) const;

    std::vector<Album> m_albums;
};

} // namespace lmp::ui
