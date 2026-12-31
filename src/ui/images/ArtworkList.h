#pragma once

#include <QColor>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QStringView>

namespace lmp::ui {

// The rules by which items without a picture of their own get one, read once from
// ":/placeholderart/artwork.json". The other clients use the same file, so an item looks
// the same everywhere: the order of its lists decides which item gets which picture.
class ArtworkList {
public:
    struct GenreArt {
        // Empty for a genre that has only an object.
        QString cover;
        QString object;
    };
    // The glow behind an object.
    struct ObjectColours {
        QColor edge;
        QColor middle;
    };

    [[nodiscard]] static const ArtworkList& shared();

    // The covers of all the artwork gradients in turn, as many for each.
    [[nodiscard]] const QStringList& covers() const { return m_covers; }
    [[nodiscard]] const QStringList& artists() const { return m_artists; }

    // The cover of the item with this id, always the same one.
    [[nodiscard]] QString coverFor(const QString& id) const;
    // The portrait of an artist by name, however it is written, because each catalogue has
    // its own id for the same artist. Takes the name or the artwork id "artist:<name>".
    [[nodiscard]] QString artistFor(const QString& nameOrArtworkId) const;

    // By the words in the genre's name; pictures for any genre when none is known.
    [[nodiscard]] const GenreArt& genreFor(const QString& name) const;
    [[nodiscard]] const QStringList& genreCovers() const { return m_genreCovers; }

    // The object on the tile of a mood or a decade: by the words in its name, or its year.
    [[nodiscard]] QString moodObjectFor(const QString& name) const;
    // Whether a name that is a mood's or a genre's is a mood's. One that is not known is.
    [[nodiscard]] bool isMood(const QString& name) const;
    [[nodiscard]] QString decadeObjectFor(const QString& name) const;
    // The same for a podcast topic, by its id.
    [[nodiscard]] QString topicObjectFor(const QString& id) const;

    // By the city's name or another name it goes by; empty for a city without a picture.
    [[nodiscard]] QString cityFor(const QString& name) const { return m_cities.value(normalised(name)); }
    [[nodiscard]] const QStringList& cities() const { return m_cityNames; }

    // The picture of a region's own chart, as "<folder>/<name>", by what the chart lists:
    // "song" (as any other), "album" or "playlist".
    [[nodiscard]] QString regionChartPicture(const QString& listed) const;

    // The covers of the generated mixes and the built-in playlists, by name.
    [[nodiscard]] const QStringList& playlistCovers() const { return m_playlistCovers; }

    // Single pictures for one place each, such as the player bar with nothing playing.
    [[nodiscard]] const QStringList& spots() const { return m_spots; }
    // Pictures of light and shade only, drawn over the accent colour.
    [[nodiscard]] const QStringList& accentLayers() const { return m_accentLayers; }

    [[nodiscard]] QStringList objects() const { return m_objects.keys(); }
    [[nodiscard]] ObjectColours coloursOf(const QString& object) const { return m_objects.value(object); }

private:
    struct Genre {
        QStringList words;
        GenreArt art;
    };

    ArtworkList();

    [[nodiscard]] static QString normalised(QStringView name);
    // The first genre whose word the name has, or nothing.
    [[nodiscard]] const GenreArt* knownGenre(const QString& name) const;
    void readCities(const QJsonObject& cities);

    QStringList m_covers;
    QStringList m_artists;
    // The first genre whose word a name has decides, so their order matters.
    QList<Genre> m_genres;
    GenreArt m_unknownGenre;
    QStringList m_genreCovers;
    // The picture by each name of its city.
    QHash<QString, QString> m_cities;
    QStringList m_cityNames;
    QHash<QString, QString> m_regionChartPictures;
    QStringList m_playlistCovers;
    QStringList m_spots;
    QStringList m_accentLayers;
    QHash<QString, ObjectColours> m_objects;
};

} // namespace lmp::ui
