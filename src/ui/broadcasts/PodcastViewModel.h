#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/catalog/CatalogModels.h"
#include "ui/broadcasts/EpisodeListModel.h"
#include "ui/broadcasts/PodcastEpisodes.h"

#include <QObject>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

namespace lmp::core {
class PlayerController;
class TrackActions;
namespace podcasts {
class EpisodePlaces;
class FollowedPodcasts;
} // namespace podcasts
} // namespace lmp::core

namespace lmp::ui {

class Navigator;
class Route;
class TrackMenuController;

// The page of one podcast (App.podcast): what it is about, whether the listener
// follows it, and its episodes, the newest or the oldest first. Follows the
// navigator: a Podcast route loads here.
//
// GUI thread only.
class PodcastViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.podcast")

    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString host READ host NOTIFY changed FINAL)
    Q_PROPERTY(QString description READ description NOTIFY changed FINAL)
    // "130 episodes · Stories".
    Q_PROPERTY(QString info READ info NOTIFY changed FINAL)
    Q_PROPERTY(QUrl artworkUrl READ artworkUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString artworkId READ artworkId NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::EpisodeListModel* episodes READ episodes CONSTANT FINAL)
    // Nothing of the podcast is known yet.
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    // More episodes are on their way, or could not be read.
    Q_PROPERTY(bool loadingMore READ loadingMore NOTIFY changed FINAL)
    Q_PROPERTY(bool moreFailed READ moreFailed NOTIFY changed FINAL)
    Q_PROPERTY(bool oldestFirst READ oldestFirst NOTIFY changed FINAL)
    Q_PROPERTY(bool canTurn READ canTurn NOTIFY changed FINAL)
    Q_PROPERTY(bool followed READ followed NOTIFY changed FINAL)
    // An episode of the podcast plays.
    Q_PROPERTY(bool playing READ playing NOTIFY changed FINAL)
    // play() goes on in the middle of an episode.
    Q_PROPERTY(bool goesOn READ goesOn NOTIFY changed FINAL)

public:
    using Answer = PodcastEpisodes::Answer;

    struct Parts {
        // Some of a podcast's episodes, or all of them where they come at once.
        PodcastEpisodes::Reader read;
        core::podcasts::EpisodePlaces& places;
        core::podcasts::FollowedPodcasts& followed;
        core::TrackActions& actions;
        core::PlayerController& player;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // Queues episodes for download as one job (title, subtitle, picture).
        std::function<bool(const QString&, const QString&, const QString&, const QList<core::Track>&)> download;
    };

    // Everything in `parts` outlives this.
    explicit PodcastViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString title() const { return m_podcast.title; }
    [[nodiscard]] QString host() const { return m_podcast.subtitle; }
    [[nodiscard]] QString description() const { return m_podcast.description; }
    [[nodiscard]] QString info() const;
    [[nodiscard]] QUrl artworkUrl() const;
    [[nodiscard]] QString artworkId() const { return m_podcast.title; }
    [[nodiscard]] EpisodeListModel* episodes() { return &m_model; }
    [[nodiscard]] bool loading() const { return m_isLoading && !m_isKnown; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] bool loadingMore() const { return m_isLoading && m_isKnown; }
    [[nodiscard]] bool moreFailed() const { return m_hasMoreFailed; }
    [[nodiscard]] bool oldestFirst() const { return m_list.order() == PodcastEpisodes::Order::OldestFirst; }
    [[nodiscard]] bool canTurn() const { return m_list.canTurn(); }
    [[nodiscard]] bool followed() const;
    [[nodiscard]] bool playing() const;
    [[nodiscard]] bool goesOn() const;

    Q_INVOKABLE void retry();
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void turnOrder();
    Q_INVOKABLE void toggleFollowed();
    // Opens the page of the podcast that the episode is from.
    void openPodcastOf(const core::Track& episode);
    // Goes on with the podcast, begins with its first episode, or pauses.
    Q_INVOKABLE void toggle();
    // Plays an episode with those after it, or pauses it.
    Q_INVOKABLE void toggleEpisode(int row);
    Q_INVOKABLE void prepareEpisodeMenu(int row, bool isDescriptionOpen);
    // The episodes on screen, for the page's menu.
    Q_INVOKABLE void shuffle();
    Q_INVOKABLE void playNext();
    Q_INVOKABLE void addToQueue();
    Q_INVOKABLE void download();

signals:
    void changed();

private:
    void followNavigator();
    void load(const Route& route);
    void read();
    void take(const PodcastEpisodes::Part& part, const Answer& answer);
    void takePodcast(const core::catalog::CatalogItem& podcast);
    [[nodiscard]] bool holdsCurrent() const;

    Parts m_parts;
    core::account::LibraryArtistIdentity m_identity;
    // What is known of it: from its route at first, then from its source.
    core::catalog::CatalogItem m_podcast;
    PodcastEpisodes m_list;
    EpisodeListModel m_model;
    QString m_error;
    // An answer to an older question is dropped.
    std::uint64_t m_request = 0;
    bool m_isLoading = false;
    bool m_isKnown = false;
    bool m_hasMoreFailed = false;
};

} // namespace lmp::ui
