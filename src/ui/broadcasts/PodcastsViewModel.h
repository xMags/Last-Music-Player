#pragma once

#include "core/catalog/BroadcastSource.h"
#include "core/model/Track.h"
#include "ui/catalog/CatalogCardModel.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

namespace lmp::core {
class PlayerController;
class TrackActions;
namespace db {
class DatabaseReader;
} // namespace db
} // namespace lmp::core

namespace lmp::ui {

class Navigator;
class TrackMenuController;

// The Podcasts page (App.podcasts): the episodes to go on with and the shows
// people in the listener's country follow. Follows the navigator; a page
// returned to shows what it held while it asks again.
//
// GUI thread only.
class PodcastsViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.podcasts")

    // Maps of title, podcast, artworkUrl, artworkId, progress (0 to 1),
    // leftText ("12 min left") and playing.
    Q_PROPERTY(QVariantList startedEpisodes READ startedEpisodes NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::CatalogCardModel* popular READ popular CONSTANT FINAL)
    // Whether startedEpisodes was read: what stands under them waits for it.
    Q_PROPERTY(bool ready READ ready NOTIFY changed FINAL)
    // Nothing to show yet.
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    // Why there are no popular shows; empty otherwise.
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)

public:
    static constexpr qsizetype StartedLimit = 8;

    struct Parts {
        // Who is asked now: the addons or the account's server.
        std::function<core::catalog::BroadcastSource&()> broadcasts;
        core::db::DatabaseReader& reader;
        core::TrackActions& actions;
        core::PlayerController& player;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // Whose listeners to answer for (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    // Everything in `parts` outlives this.
    explicit PodcastsViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QVariantList startedEpisodes() const;
    [[nodiscard]] CatalogCardModel* popular() { return &m_popular; }
    [[nodiscard]] bool ready() const { return m_isReady; }
    [[nodiscard]] bool loading() const { return m_isAsking && m_popular.count() == 0; }
    [[nodiscard]] QString error() const { return m_error; }

    // Asks again, when the page is open.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void playEpisode(int row);
    Q_INVOKABLE void prepareEpisodeMenu(int row);
    Q_INVOKABLE void openPopular(int row);

signals:
    void changed();

private:
    void readStarted();
    void askForPopular();
    void showPopular(const core::catalog::BroadcastSource::Podcasts& answer);
    [[nodiscard]] QVariantMap episodeCard(const core::Track& episode) const;

    Parts m_parts;
    CatalogCardModel m_popular;
    QList<core::Track> m_started;
    QString m_error;
    // Where the last answer came from: the other source cannot open it.
    const core::catalog::BroadcastSource* m_source = nullptr;
    // An answer to an older question is dropped.
    std::uint64_t m_request = 0;
    bool m_isAsking = false;
    bool m_isReady = false;
};

} // namespace lmp::ui
