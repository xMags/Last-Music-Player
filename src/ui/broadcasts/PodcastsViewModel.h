#pragma once

#include "core/catalog/BroadcastSource.h"
#include "core/model/Track.h"
#include "ui/broadcasts/EpisodeListModel.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/library/CollectionCardModel.h"
#include "ui/navigation/Route.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

namespace lmp::core {
class PlayerController;
class TrackActions;
namespace podcasts {
class EpisodePlaces;
class FollowedPodcasts;
class NewEpisodes;
} // namespace podcasts
} // namespace lmp::core

namespace lmp::ui {

class Navigator;
class TrackMenuController;

// The Podcasts page (App.podcasts): what to go on with, what is new in the
// podcasts the listener follows, those podcasts, the topics to browse by, and
// the podcasts people in their country listen to. A search takes the place of
// all of it. The pages with every new episode, every followed podcast and every
// topic show from here too.
//
// Follows the navigator; a page returned to shows what it held while it asks
// again. The search stays until the application closes.
//
// GUI thread only.
class PodcastsViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.podcasts")

    // The first is the page's main card. They stay in place while it is open.
    Q_PROPERTY(lmp::ui::EpisodeListModel* leads READ leads CONSTANT FINAL)
    // Every one of `leads` was started before.
    Q_PROPERTY(bool leadsStarted READ leadsStarted NOTIFY changed FINAL)
    // Whether the lead that toggleLead() goes on with was started, and whether one plays.
    Q_PROPERTY(bool leadStarted READ leadStarted NOTIFY changed FINAL)
    Q_PROPERTY(bool leadPlaying READ leadPlaying NOTIFY leadPlayingChanged FINAL)
    // How many of them the page has room for.
    Q_PROPERTY(int leadColumns READ leadColumns WRITE setLeadColumns NOTIFY changed FINAL)
    // The newest that aren't among the leads, and every new one there is.
    Q_PROPERTY(lmp::ui::EpisodeListModel* latest READ latest CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::EpisodeListModel* allLatest READ allLatest CONSTANT FINAL)
    Q_PROPERTY(bool hasMoreLatest READ hasMoreLatest NOTIFY changed FINAL)
    // The new episodes are being asked for, and none are known yet.
    Q_PROPERTY(bool latestLoading READ latestLoading NOTIFY changed FINAL)
    Q_PROPERTY(bool latestFailed READ latestFailed NOTIFY changed FINAL)
    // One row of the podcasts the listener follows, and all of them.
    Q_PROPERTY(lmp::ui::CatalogCardModel* followed READ followed CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CatalogCardModel* allFollowed READ allFollowed CONSTANT FINAL)
    Q_PROPERTY(bool hasMoreFollowed READ hasMoreFollowed NOTIFY changed FINAL)
    // The tiles of the topics; none where there is one list only.
    Q_PROPERTY(lmp::ui::CollectionCardModel* topics READ topics CONSTANT FINAL)
    // The popular podcasts, in full rows, or those by `name`.
    Q_PROPERTY(lmp::ui::CatalogCardModel* found READ found CONSTANT FINAL)
    // What is typed into the search, and whether it is enough to search for.
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(bool searching READ searching NOTIFY changed FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    // Why `found` is empty; empty otherwise.
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    // Asking again may help.
    Q_PROPERTY(bool canRetry READ canRetry NOTIFY changed FINAL)
    // How many podcasts fit in a row.
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged FINAL)

public:
    static constexpr int MostLeads = 4;
    static constexpr qsizetype LatestCount = 6;
    // Fewer letters aren't searched for.
    static constexpr qsizetype ShortestName = 2;

    struct Parts {
        // Who is asked now: the addons or the account's server.
        std::function<core::catalog::BroadcastSource&()> broadcasts;
        const core::podcasts::EpisodePlaces& places;
        const core::podcasts::FollowedPodcasts& followed;
        core::podcasts::NewEpisodes& newEpisodes;
        core::TrackActions& actions;
        core::PlayerController& player;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // Whose listeners to answer for (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    // Any page about podcasts, one podcast's included.
    [[nodiscard]] static bool isPodcastPage(Route::Kind kind);

    // Everything in `parts` outlives this.
    explicit PodcastsViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] EpisodeListModel* leads() { return &m_leads; }
    [[nodiscard]] bool leadsStarted() const;
    [[nodiscard]] bool leadStarted() const { return isLeadStarted(nextLead()); }
    [[nodiscard]] bool leadPlaying() const { return m_isLeadPlaying; }
    [[nodiscard]] int leadColumns() const { return m_leadColumns; }
    void setLeadColumns(int columns);
    [[nodiscard]] EpisodeListModel* latest() { return &m_latest; }
    [[nodiscard]] EpisodeListModel* allLatest() { return &m_allLatest; }
    [[nodiscard]] bool hasMoreLatest() const { return m_hasMoreLatest; }
    [[nodiscard]] bool latestLoading() const;
    [[nodiscard]] bool latestFailed() const { return m_hasLatestFailed; }
    [[nodiscard]] CatalogCardModel* followed() { return &m_followed; }
    [[nodiscard]] CatalogCardModel* allFollowed() { return &m_allFollowed; }
    [[nodiscard]] bool hasMoreFollowed() const { return m_allFollowed.count() > m_followed.count(); }
    [[nodiscard]] CollectionCardModel* topics() { return &m_topics; }
    [[nodiscard]] CatalogCardModel* found() { return &m_found; }
    [[nodiscard]] QString name() const { return m_name; }
    [[nodiscard]] bool searching() const { return m_name.size() >= ShortestName; }
    [[nodiscard]] bool loading() const { return m_isAsking && m_found.count() == 0; }
    [[nodiscard]] QString error() const { return m_found.count() == 0 ? m_error : QString(); }
    [[nodiscard]] bool canRetry() const { return m_canRetry; }
    [[nodiscard]] int columns() const { return m_columns; }
    void setColumns(int columns);

    // Asks again, when one of the pages is open.
    Q_INVOKABLE void refresh();
    // Podcasts by this name, or the page again when it is too short.
    Q_INVOKABLE void find(const QString& name);
    Q_INVOKABLE void openLatest();
    Q_INVOKABLE void openFollowed();
    Q_INVOKABLE void openTopics();
    // One of `topics`.
    Q_INVOKABLE void openTopic(int row);
    // A podcast of `podcasts`, a list on any of the podcast pages.
    Q_INVOKABLE void openPodcast(lmp::ui::CatalogCardModel* podcasts, int row);
    // Plays an episode of `episodes`, one of this object's lists, with those
    // after it, or pauses the one that plays.
    Q_INVOKABLE void toggleEpisode(lmp::ui::EpisodeListModel* episodes, int row);
    // Goes on with the lead that the player holds, or with the first, or pauses it.
    Q_INVOKABLE void toggleLead();
    // Opens the page of the episode's podcast.
    Q_INVOKABLE void openPodcastOf(lmp::ui::EpisodeListModel* episodes, int row);
    Q_INVOKABLE void prepareEpisodeMenu(lmp::ui::EpisodeListModel* episodes, int row);

signals:
    void changed();
    void columnsChanged();
    void leadPlayingChanged();
    // `found` holds others than before.
    void foundChanged();

private:
    void followNavigator();
    void followSource();
    void askForLatest();
    void showLatest();
    void followLeads();
    // The one that the player holds, or the first.
    [[nodiscard]] int nextLead() const;
    [[nodiscard]] bool isLeadStarted(int row) const;
    void showFollowed();
    // The popular podcasts, or those by the name.
    void askForPodcasts();
    void askForPopular();
    void askForNamed();
    void showTopics();
    void showPopular();
    void showPodcasts(const QList<core::catalog::CatalogItem>& podcasts);
    void showFailure(const core::Failure& failure, const QString& message);

    Parts m_parts;
    EpisodeListModel m_leads;
    EpisodeListModel m_latest;
    EpisodeListModel m_allLatest;
    CatalogCardModel m_followed;
    CatalogCardModel m_allFollowed;
    CollectionCardModel m_topics;
    CatalogCardModel m_found;
    core::catalog::PodcastChart m_chart;
    QString m_name;
    QString m_error;
    // Where the last answers came from: another source cannot open them.
    const core::catalog::BroadcastSource* m_source = nullptr;
    // An answer to an older question is dropped.
    std::uint64_t m_request = 0;
    std::uint64_t m_latestRequest = 0;
    int m_columns = 0;
    int m_leadColumns = MostLeads;
    bool m_isLeadPlaying = false;
    bool m_isAsking = false;
    bool m_isAskingLatest = false;
    bool m_hasLatestFailed = false;
    bool m_hasMoreLatest = false;
    bool m_canRetry = false;
};

} // namespace lmp::ui
