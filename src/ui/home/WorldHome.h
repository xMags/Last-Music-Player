#pragma once

#include "core/melometa/DailyLists.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/home/HomeListModels.h"
#include "ui/home/WorldCountryPicker.h"
#include "ui/library/CollectionCardModel.h"
#include "ui/tracks/TrackListModel.h"

#include <QList>
#include <QObject>
#include <QString>

#include <cstdint>
#include <optional>

namespace lmp::core {
class TrackActions;
}

namespace lmp::core::melometa {
class HomeCountry;
}

namespace lmp::ui {

// The part of Home that Melometa's daily lists fill: new releases, popular
// artists and top songs, of the world or of one country, and the genres.
// Empty until the lists are read, and while there are none.
//
// GUI thread only.
class WorldHome final : public QObject {
    Q_OBJECT

public:
    static constexpr int CardLimit = 20;
    static constexpr int TopSongLimit = 5;

    // All outlive this object; `actions` knows which songs are liked.
    WorldHome(core::melometa::DailyListsStore& lists, core::melometa::HomeCountry& country,
              core::TrackActions& actions, QObject* parent = nullptr);

    // Reads the lists when they are new, and finds out which country's to
    // show; changed() follows.
    void load();
    // Forgets everything (another music source).
    void reset();

    // The sections that have something to show, in Home's order.
    [[nodiscard]] QList<HomeSectionListModel::Section> sections() const;
    // The cards of the new releases or popular artists; null for another key.
    [[nodiscard]] CatalogCardModel* cards(const QString& key);
    [[nodiscard]] TrackListModel* topSongs() { return &m_topSongs; }
    [[nodiscard]] CollectionCardModel* genres() { return &m_genres; }
    [[nodiscard]] WorldCountryPicker* country() { return &m_country; }

signals:
    void changed();

private:
    void readLists();
    void show(const core::melometa::DailyLists& lists);

    core::melometa::DailyListsStore& m_lists;
    core::melometa::HomeCountry& m_wantedCountry;
    core::TrackActions& m_actions;
    std::uint64_t m_request = 0;
    // Between load() and reset(): Home is Melometa's.
    bool m_active = false;
    QString m_newReleasesTitle;
    QString m_popularArtistsTitle;
    QString m_topSongsTitle;
    // Children of this object: QML would take over, and delete, a model
    // without a parent that a function hands it.
    CatalogCardModel m_newReleases;
    CatalogCardModel m_popularArtists;
    TrackListModel m_topSongs;
    CollectionCardModel m_genres;
    WorldCountryPicker m_country;
};

} // namespace lmp::ui
