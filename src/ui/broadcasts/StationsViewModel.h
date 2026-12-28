#pragma once

#include "core/catalog/BroadcastSource.h"
#include "ui/broadcasts/StationStopModel.h"
#include "ui/broadcasts/StationStops.h"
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
// a country, sorted by what they play onto the stops of a dial, or those by a
// name. The dial begins with the stations the listener saved, once there are
// any. Follows the navigator; a page returned to shows what it held while it
// asks again.
//
// GUI thread only.
class StationsViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.stations")

    Q_PROPERTY(lmp::ui::TrackListModel* recent READ recent CONSTANT FINAL)
    // The first stations of the tuned stop, with more after showMore(), or those by `name`.
    Q_PROPERTY(lmp::ui::TrackListModel* found READ found CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::StationStopModel* stops READ stops CONSTANT FINAL)
    // The row of `stops` the dial is on; one that goes away gives way to the
    // popular stations.
    Q_PROPERTY(int tuned READ tuned NOTIFY changed FINAL)
    // One of the tuned stop's stations plays.
    Q_PROPERTY(bool onAir READ onAir NOTIFY changed FINAL)
    // How many stations fit in a row: a stop shows full rows only.
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged FINAL)
    // The name searched for; empty while a country's stations show.
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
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
    static constexpr qsizetype RecentLimit = 4;
    // How many of a stop show at first, and how many more each time.
    static constexpr qsizetype StationsPerStep = 60;

    struct Parts {
        // Asks whoever has stations now. followSource() tells of another one.
        core::catalog::BroadcastSource& broadcasts;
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
    [[nodiscard]] StationStopModel* stops() { return &m_stopModel; }
    [[nodiscard]] int tuned() const;
    [[nodiscard]] bool onAir() const { return m_isOnAir; }
    [[nodiscard]] int columns() const { return m_columns; }
    void setColumns(int columns);
    [[nodiscard]] QString name() const { return m_name; }
    [[nodiscard]] bool ready() const { return m_isReady; }
    [[nodiscard]] bool loading() const { return m_isAsking && m_found.count() == 0; }
    [[nodiscard]] QString error() const { return m_found.count() == 0 ? m_error : QString(); }
    [[nodiscard]] QString countryName() const;
    [[nodiscard]] QString countrySearch() const { return m_countrySearch; }
    void setCountrySearch(const QString& search);
    [[nodiscard]] QVariantList countryChoices() const;

    // Asks again, when the page is open.
    Q_INVOKABLE void refresh();
    // Others give the stations from now on, who may not play those shown.
    void followSource();
    // Stations by this name, or the country's again when it is empty.
    Q_INVOKABLE void find(const QString& name);
    // Opens the page at the saved stations, or where the dial was while none is saved.
    // False if it shows them already.
    Q_INVOKABLE bool openSaved();
    // Turns the dial to a row of `stops`.
    Q_INVOKABLE void tune(int stop);
    // The page came near the last of `found`: more of the tuned stop follow, if there are any.
    Q_INVOKABLE void showMore();
    // Plays the tuned stop from its first station, or pauses the one that plays.
    Q_INVOKABLE void toggleTuned();
    // A code of `countryChoices`; ends a search by name.
    Q_INVOKABLE void chooseCountry(const QString& code);
    // A station of `stations`, which is one of this object's lists.
    Q_INVOKABLE void play(lmp::ui::TrackListModel* stations, int row);
    // Saves a station of `found`, or takes it out.
    Q_INVOKABLE void toggleSaved(int row);
    Q_INVOKABLE void prepareMenu(lmp::ui::TrackListModel* stations, int row);

signals:
    void changed();
    void columnsChanged();
    // `found` holds the stations of another stop.
    void tunedStationsChanged();
    void countryChoicesChanged();

private:
    void readRecent();
    void askForStations();
    void showAnswer(const core::catalog::BroadcastSource::Stations& answer);
    // Puts these on the dial, after the saved ones.
    void showCountry(const QList<StationStop>& stops);
    void gatherStops();
    void showTuned();
    // Leaves the dial without the country's stations.
    void forgetStations();
    void followSavedStations();
    void followPlayer();
    void followState();
    [[nodiscard]] bool tunedHoldsCurrent() const;
    // Empty for the whole world.
    [[nodiscard]] QString country() const;

    Parts m_parts;
    TrackListModel m_recent;
    TrackListModel m_found;
    StationStopModel m_stopModel;
    // The country's. The first, the popular ones, is always there, without
    // stations while they are asked for. A search by name leaves them as they
    // are.
    QList<StationStop> m_countryStops{StationStop{}};
    // The whole dial: the saved stations, if there are any, then the country's.
    QList<StationStop> m_stops;
    // The one the dial is on, without its stations.
    StationStop m_tunedStop{.isSaved = true};
    qsizetype m_shownLimit = StationsPerStep;
    int m_columns = 0;
    QString m_name;
    // Picked on this page, for as long as the application runs.
    std::optional<QString> m_pickedCountry;
    QString m_countrySearch;
    QString m_error;
    // An answer to an older question is dropped.
    std::uint64_t m_request = 0;
    bool m_isAsking = false;
    bool m_isReady = false;
    bool m_isOnAir = false;
};

} // namespace lmp::ui
