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
#include <functional>
#include <optional>

namespace lmp::core {
class TrackActions;
}

namespace lmp::core::melometa {
class HomeCountry;
}

namespace lmp::ui {

// The app's own sections of Home, whoever fills them: songs like the listener's
// own, then the new releases, popular artists and top songs of the world or of
// one country, the countries, albums, moods, genres and decades. The addons'
// daily lists fill them, or those of the account's server. Empty until the
// lists are read, and while there are none.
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
        // Whether the first lists of this PC are being downloaded.
        std::function<bool()> listsToCome = {};
    };

    // Everything in `parts` outlives this object.
    explicit WorldHome(const Parts& parts, QObject* parent = nullptr);

    // Where the country of a server's lists is picked.
    enum class CountryChoice { Here, OnServer };

    // Reads the lists when they are new, finds out which country's to show,
    // and looks for songs like those of the listener's favourite artists;
    // changed() follows.
    void load(const QStringList& favouriteArtists);
    // Reads the lists again, if they are shown.
    void refresh();
    // The lists of the account's server, in place of the addons'.
    void showServed(const core::melometa::DailyLists& lists, CountryChoice choice);
    // Forgets them, if they are shown: Home is the addons' again.
    void forgetServed();
    // Forgets everything (another music source).
    void reset();

    // The sections that have something to show, in Home's order; while there
    // is nothing yet but lists are to come, the places of those they fill.
    [[nodiscard]] QList<HomeSectionListModel::Section> sections() const;
    // The lists are being read, and there is nothing yet.
    [[nodiscard]] bool isReading() const { return m_isReading && isEmpty(); }
    // The same, or they are still being downloaded.
    [[nodiscard]] bool isLoading() const;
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
    // Nothing the addons were asked for is shown any more.
    void stopReading();
    void show(const core::melometa::DailyLists& lists);
    void showSimilarSongs();
    // No list has anything; songs like the listener's own do not count.
    [[nodiscard]] bool isEmpty() const;
    // The lists name it themselves, once they are here.
    [[nodiscard]] QString topSongsTitle() const;

    core::melometa::DailyListsSource& m_lists;
    core::melometa::HomeCountry& m_wantedCountry;
    core::melometa::SimilarSongs& m_similarSongs;
    core::TrackActions& m_actions;
    const std::function<bool()> m_listsToCome;
    std::uint64_t m_request = 0;
    bool m_isReading = false;
    // Between load() and reset(): Home is the addons'.
    bool m_active = false;
    bool m_showsServed = false;
    // Named before the lists are here, for the places they will take.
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
