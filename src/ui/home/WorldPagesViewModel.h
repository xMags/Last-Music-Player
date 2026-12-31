#pragma once

#include "core/async/Result.h"
#include "core/melometa/DailyLists.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/home/CountryCardModel.h"
#include "ui/tracks/TrackListModel.h"

#include <QFuture>
#include <QHash>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>
#include <optional>

namespace lmp::core {
class PlayerController;
class TrackActions;
} // namespace lmp::core

namespace lmp::ui {

class Navigator;
class TrackMenuController;

// The pages behind Home's countries (App.world): "Around the world"
// with every country, and one country's artists, songs and new releases.
// Follows the navigator; a page returned to shows what it held at once.
//
// GUI thread only.
class WorldPagesViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.world")

    // The countries by name, after the whole world where it has a page too.
    Q_PROPERTY(lmp::ui::CountryCardModel* countries READ countries CONSTANT FINAL)
    // The open country.
    Q_PROPERTY(QString countryName READ countryName NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::CatalogCardModel* popularArtists READ popularArtists CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* topSongs READ topSongs CONSTANT FINAL)
    // Empty for a country without any.
    Q_PROPERTY(lmp::ui::CatalogCardModel* newReleases READ newReleases CONSTANT FINAL)
    // The open page's lists are still on their way and it has nothing yet.
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    // Why the page has nothing to show; empty otherwise.
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)

public:
    static constexpr int CardLimit = 20;
    static constexpr int TopSongLimit = 6;

    struct Parts {
        core::melometa::DailyListsSource& lists;
        core::TrackActions& actions;
        core::PlayerController& player;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // Brings a country's lists to this PC (ListsDownload::fetchCountry);
        // may be empty.
        std::function<QFuture<void>(const QString& code)> fetchCountry = {};
        // What the account's server has in place of `lists`, while it is used
        // (HomeViewModel::servedLists); may be empty.
        std::function<std::optional<core::melometa::DailyLists>()> servedLists = {};
        // The pages of the countries that server has in `servedLists` without
        // a playlist that stands for them.
        core::melometa::DailyListsSource* servedWorld = nullptr;
    };

    // Everything in `parts` outlives this.
    explicit WorldPagesViewModel(const Parts& parts, QObject* parent = nullptr);

    [[nodiscard]] CountryCardModel* countries() { return &m_countries; }
    [[nodiscard]] QString countryName() const;
    [[nodiscard]] CatalogCardModel* popularArtists() { return &m_popularArtists; }
    [[nodiscard]] TrackListModel* topSongs() { return &m_topSongs; }
    [[nodiscard]] CatalogCardModel* newReleases() { return &m_newReleases; }
    [[nodiscard]] bool loading() const { return m_loading; }
    [[nodiscard]] QString error() const { return m_error; }

    // The open page reads its lists again: they were replaced, or did not come.
    Q_INVOKABLE void refresh();

    Q_INVOKABLE void openCountry(int row);
    // An artist or a release of the open country.
    Q_INVOKABLE void openCard(lmp::ui::CatalogCardModel* cards, int row);
    Q_INVOKABLE void playSong(int row);
    Q_INVOKABLE void likeSong(int row);
    Q_INVOKABLE void prepareSongMenu(int row);
    // One of the open country's lists in full.
    Q_INVOKABLE void seeAllArtists();
    Q_INVOKABLE void seeAllSongs();
    Q_INVOKABLE void seeAllReleases();

signals:
    void changed();

private:
    using Lists = core::Result<core::melometa::DailyLists>;
    // What a country without lists on this PC means.
    enum class Missing { IsAnError, IsToCome };

    void followNavigator();
    void readCountries();
    // All of the account's server; those on Home when they do not come.
    void readServedCountries(const core::melometa::DailyLists& home);
    void showServedCountries(const QList<core::melometa::DailyLists::Country>& countries);
    void readCountry(const QString& code);
    // Shows the country as it is on this PC.
    void showStoredCountry(const QString& country, Missing missing);
    // Shows the country as `lists` has it.
    void loadCountry(core::melometa::DailyListsSource& lists, const QString& country, Missing missing);
    void showCountries(const core::melometa::DailyLists& lists);
    // An empty one clears the page.
    void showCountry(const core::melometa::DailyLists& lists);
    // The page shows what it has, or why it has nothing.
    void finishLoading(const QString& error = {});
    void followPlayer();
    void seeAll(const QString& shelf);

    core::melometa::DailyListsSource& m_lists;
    core::TrackActions& m_actions;
    core::PlayerController& m_player;
    TrackMenuController& m_trackMenu;
    Navigator& m_navigator;
    const std::function<QFuture<void>(const QString& code)> m_fetchCountry;
    const std::function<std::optional<core::melometa::DailyLists>()> m_servedLists;
    core::melometa::DailyListsSource* m_servedWorld;
    // Answers for a page since left are dropped.
    std::uint64_t m_request = 0;
    QString m_code;
    bool m_loading = false;
    QString m_error;
    // How the open country's lists look in full, by their ids.
    QHash<QString, catalog_routes::ShelfLook> m_looks;
    CountryCardModel m_countries;
    CatalogCardModel m_popularArtists;
    TrackListModel m_topSongs;
    CatalogCardModel m_newReleases;
};

} // namespace lmp::ui
