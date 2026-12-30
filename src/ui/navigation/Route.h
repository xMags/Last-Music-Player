#pragma once

#include <QMap>
#include <QMetaType>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// One place in the application: a main view, or a catalogue page with the
// parameters that name it. Routes are plain values; RouteRules builds the
// catalogue ones and refuses parameters that do not name a page.
class Route {
    Q_GADGET
    QML_VALUE_TYPE(route)

    Q_PROPERTY(Kind kind READ kind CONSTANT FINAL)

public:
    enum class Kind {
        Home,
        Browse,
        Library,
        // The list of its topics, or the topic of param "topic" ("playback", "addons"...).
        Settings,
        Offline,
        Podcasts,
        // The new episodes of the followed podcasts, and those podcasts.
        NewEpisodes,
        FollowedPodcasts,
        // Every topic to browse podcasts by, and one of them: params "id" and "name".
        PodcastTopics,
        PodcastTopic,
        // Live radio.
        Stations,
        // An album, song, playlist or artist from the catalogue, by its id.
        CatalogDetail,
        // An artist from the user's library, by its public id.
        LibraryArtist,
        // An artist or a release known by its source identity.
        SourceArtist,
        SourceAlbum,
        // A podcast, known the same way.
        Podcast,
        // A playlist opened from an external link.
        ExternalPlaylist,
        // The item behind a share link.
        Shared,
        // One section of an artist page (top songs, albums, ...).
        ArtistSection,
        // The remixes and uploads of a search, one kind at a time: params
        // "query" and "type" (catalog::resourceTypeName).
        Uploads,
        // A discovery shelf with a page of its own.
        Shelf,
        // A list of charts, and one chart.
        Charts,
        Chart,
        // Every country with music lists of its own, and one country.
        AroundTheWorld,
        Country,
        // Every mood, every genre and every decade of Home.
        Moods,
        Genres,
        Decades,
        // A collection of the local library: params "kind" (album, artist,
        // genre, playlist, system or mix), "key" and "title".
        Collection,
    };
    Q_ENUM(Kind)

    Route() = default;
    explicit Route(Kind kind, QMap<QString, QString> params = {});

    [[nodiscard]] Kind kind() const { return m_kind; }
    [[nodiscard]] bool isMainView() const;
    // A parameter by name; empty when the route has none of that name.
    Q_INVOKABLE QString param(const QString& name) const;
    [[nodiscard]] const QMap<QString, QString>& params() const { return m_params; }
    void setParam(const QString& name, const QString& value) { m_params.insert(name, value); }

    friend bool operator==(const Route&, const Route&) = default;

private:
    Kind m_kind = Kind::Home;
    QMap<QString, QString> m_params;
};

// The route kinds for QML, as `Route.Settings` and so on.
namespace RouteForeign {
Q_NAMESPACE
QML_NAMED_ELEMENT(Route)
QML_FOREIGN_NAMESPACE(lmp::ui::Route)
} // namespace RouteForeign

} // namespace lmp::ui

Q_DECLARE_METATYPE(lmp::ui::Route)
