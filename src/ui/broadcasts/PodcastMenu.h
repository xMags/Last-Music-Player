#pragma once

#include "core/catalog/CatalogModels.h"
#include "ui/broadcasts/PodcastEpisodes.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/menus/MenuItemListModel.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>

namespace lmp::core {
class PlayerController;
class TrackActions;
namespace podcasts {
class EpisodePlaces;
class FollowedPodcasts;
} // namespace podcasts
} // namespace lmp::core

namespace lmp::ui {

class ToastQueue;

// The menu of a podcast's card (App.podcastMenu): plays the podcast, or
// follows it.
//
// GUI thread only.
class PodcastMenu final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.podcastMenu")

    Q_PROPERTY(lmp::ui::MenuItemListModel* menu READ menu CONSTANT FINAL)

public:
    struct Parts {
        PodcastEpisodes::Reader read;
        const core::podcasts::EpisodePlaces& places;
        core::podcasts::FollowedPodcasts& followed;
        core::TrackActions& actions;
        core::PlayerController& player;
        ToastQueue& toasts;
    };

    // Everything in `parts` outlives this.
    explicit PodcastMenu(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] MenuItemListModel* menu() { return &m_menu; }

    // Fills the menu for the podcast at `row`. False when there is none.
    Q_INVOKABLE bool prepare(lmp::ui::CatalogCardModel* podcasts, int row);
    Q_INVOKABLE void trigger(const QString& itemId);

private:
    void play();
    // Reads the podcast's episodes, and plays them.
    void readAndPlay();

    Parts m_parts;
    MenuItemListModel m_menu;
    core::catalog::CatalogItem m_podcast;
    // The episodes of a podcast chosen earlier are dropped.
    std::uint64_t m_request = 0;
};

} // namespace lmp::ui
