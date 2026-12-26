#pragma once

#include "core/melometa/DailyLists.h"
#include "core/melometa/SimilarSongs.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/home/CountryCardModel.h"
#include "ui/home/HomeListModels.h"
#include "ui/home/WorldCountryPicker.h"
#include "ui/library/CollectionCardModel.h"
#include "ui/tracks/TrackListModel.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

namespace lmp::core {
class TrackActions;
}

namespace lmp::core::melometa {
class HomeCountry;
}

namespace lmp::ui {

// The part of Home that the addons fill: songs like the listener's own, and
// from their daily lists the new releases, popular artists and top songs of the
// world or of one country, then the countries, albums, moods, genres and decades.
// Empty until the lists are read, and while there are none.
//
// GUI thread only.
class WorldHome final : public QObject {
    Q_OBJECT

public:
    static constexpr int CardLimit = 20;
    static constexpr int TopSongLimit = 5;
    // Two rows of four.
    static constexpr int CountryLimit = 8;

    static constexpr QLatin1StringView Countries{"around-the-world"};
    // Not "moods": the account's Home has a shelf of that name.
    static constexpr QLatin1StringView Moods{"all-moods"};
    static constexpr QLatin1StringView Genres{"all-genres"};
    static constexpr QLatin1StringView Decades{"all-decades"};

    struct Parts {
        core::melometa::DailyListsSource& lists;
        core::melometa::HomeCountry& country;
        core::melometa::SimilarSongs& similarSongs;
        // Knows which songs are liked.
        core::TrackActions& actions;
    };

    // Everything in `parts` outlives this object.
    explicit WorldHome(const Parts& parts, QObject* parent = nullptr);

    // Reads the lists when they are new, finds out which country's to show,
    // and looks for songs like those of the listener's favourite artists;
    // changed() follows.
    void load(const QStringList& favouriteArtists);
    // Reads the lists again, if they are shown.
    void refresh();
    // Forgets everything (another music source).
    void reset();

    // The sections that have something to show, in Home's order.
    [[nodiscard]] QList<HomeSectionListModel::Section> sections() const;
    // The cards of a "catalog" section; null for another key.
    [[nodiscard]] CatalogCardModel* cards(const QString& key);
    [[nodiscard]] TrackListModel* topSongs() { return &m_topSongs; }
    [[nodiscard]] CollectionCardModel* moods() { return &m_moods; }
    [[nodiscard]] CollectionCardModel* genres() { return &m_genres; }
    [[nodiscard]] CollectionCardModel* decades() { return &m_decades; }
    [[nodiscard]] CountryCardModel* countries() { return &m_countries; }
    [[nodiscard]] WorldCountryPicker* country() { return &m_country; }

signals:
    void changed();

private:
    void readLists();
    void show(const core::melometa::DailyLists& lists);
    void showSimilarSongs();

    core::melometa::DailyListsSource& m_lists;
    core::melometa::HomeCountry& m_wantedCountry;
    core::melometa::SimilarSongs& m_similarSongs;
    core::TrackActions& m_actions;
    std::uint64_t m_request = 0;
    // Between load() and reset(): Home is the addons'.
    bool m_active = false;
    QString m_newReleasesTitle;
    QString m_popularArtistsTitle;
    QString m_topSongsTitle;
    QString m_popularAlbumsTitle;
    // Children of this object: QML would take over, and delete, a model
    // without a parent that a function hands it.
    CatalogCardModel m_newReleases;
    CatalogCardModel m_popularArtists;
    TrackListModel m_topSongs;
    CatalogCardModel m_becauseYouLike;
    CatalogCardModel m_popularAlbums;
    CountryCardModel m_countries;
    CollectionCardModel m_moods;
    CollectionCardModel m_genres;
    CollectionCardModel m_decades;
    WorldCountryPicker m_country;
};

} // namespace lmp::ui
