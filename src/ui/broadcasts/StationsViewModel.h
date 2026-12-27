#pragma once

#include "core/catalog/BroadcastSource.h"
#include "ui/tracks/TrackListModel.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>
#include <optional>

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

// The Live radio page (App.stations): the stations played last, and those of
// a country or by a name. Follows the navigator; a page returned to shows
// what it held while it asks again.
//
// GUI thread only.
class StationsViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.stations")

    Q_PROPERTY(lmp::ui::TrackListModel* recent READ recent CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* found READ found CONSTANT FINAL)
    // The name searched for; empty while a country's stations show.
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    // What `found` holds: "Popular in India", say.
    Q_PROPERTY(QString heading READ heading NOTIFY changed FINAL)
    // Whether `recent` was read: what stands under it waits for it.
    Q_PROPERTY(bool ready READ ready NOTIFY changed FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    // Why `found` is empty; empty otherwise.
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    Q_PROPERTY(QString countryName READ countryName NOTIFY changed FINAL)
    Q_PROPERTY(QString countrySearch READ countrySearch WRITE setCountrySearch NOTIFY countryChoicesChanged FINAL)
    // The whole world, then the countries, those `countrySearch` matches by
    // name: maps of name, code (what chooseCountry() takes) and selected.
    Q_PROPERTY(QVariantList countryChoices READ countryChoices NOTIFY countryChoicesChanged FINAL)

public:
    static constexpr qsizetype RecentLimit = 12;

    struct Parts {
        // Who is asked now: the addons or the account's server.
        std::function<core::catalog::BroadcastSource&()> broadcasts;
        core::db::DatabaseReader& reader;
        core::TrackActions& actions;
        core::PlayerController& player;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // The country to start with (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    // Everything in `parts` outlives this.
    explicit StationsViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] TrackListModel* recent() { return &m_recent; }
    [[nodiscard]] TrackListModel* found() { return &m_found; }
    [[nodiscard]] QString name() const { return m_name; }
    [[nodiscard]] QString heading() const;
    [[nodiscard]] bool ready() const { return m_isReady; }
    [[nodiscard]] bool loading() const { return m_isAsking && m_found.count() == 0; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] QString countryName() const;
    [[nodiscard]] QString countrySearch() const { return m_countrySearch; }
    void setCountrySearch(const QString& search);
    [[nodiscard]] QVariantList countryChoices() const;

    // Asks again, when the page is open.
    Q_INVOKABLE void refresh();
    // Stations by this name, or the country's again when it is empty.
    Q_INVOKABLE void find(const QString& name);
    // A code of `countryChoices`; ends a search by name.
    Q_INVOKABLE void chooseCountry(const QString& code);
    // A station of `stations`, which is one of this object's lists.
    Q_INVOKABLE void play(lmp::ui::TrackListModel* stations, int row);
    Q_INVOKABLE void prepareMenu(lmp::ui::TrackListModel* stations, int row);

signals:
    void changed();
    void countryChoicesChanged();

private:
    void readRecent();
    void askForStations();
    void showFound(const core::catalog::BroadcastSource::Stations& answer);
    void followPlayer();
    // Empty for the whole world.
    [[nodiscard]] QString country() const;

    Parts m_parts;
    TrackListModel m_recent;
    TrackListModel m_found;
    QString m_name;
    // Picked on this page, for as long as the application runs.
    std::optional<QString> m_pickedCountry;
    QString m_countrySearch;
    QString m_error;
    // Where the last answer came from: the other source cannot open it.
    const core::catalog::BroadcastSource* m_source = nullptr;
    // An answer to an older question is dropped.
    std::uint64_t m_request = 0;
    bool m_isAsking = false;
    bool m_isReady = false;
};

} // namespace lmp::ui
