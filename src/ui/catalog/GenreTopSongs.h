#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <optional>

#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"
#include "ui/tracks/TrackListModel.h"

namespace lmp::core {
class TrackActions;
namespace catalog {
class CatalogService;
}
} // namespace lmp::core

namespace lmp::ui {

class Navigator;
class TrackMenuController;

// The songs played most in the genre on screen, above its playlists: the first few of the
// genre's chart. Only some genres have a chart, and not in every country; the others show
// nothing here, and neither does a chart that cannot be loaded.
//
// GUI thread only.
class GenreTopSongs : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.catalogPage")

    Q_PROPERTY(lmp::ui::TrackListModel* topSongs READ topSongs CONSTANT FINAL)
    // The songs are on their way, or it is not known yet whether there are any.
    Q_PROPERTY(bool pending READ pending NOTIFY changed FINAL)

public:
    static constexpr qsizetype SongsShown = 6;

    struct Parts {
        core::catalog::CatalogService& catalog;
        core::TrackActions& actions;
        TrackMenuController& trackMenu;
        Navigator& navigator;
    };

    // Everything in `parts` outlives this object.
    explicit GenreTopSongs(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] TrackListModel* topSongs() { return &m_topSongs; }
    [[nodiscard]] bool pending() const { return m_pending; }
    // All that came of the chart, not only those that show.
    [[nodiscard]] const QList<core::Track>& songs() const { return m_songs; }

    void showFor(const QString& genre);
    void clear();

    Q_INVOKABLE void playSong(int row);
    Q_INVOKABLE void likeSong(int row);
    Q_INVOKABLE void prepareSongMenu(int row);
    // Opens the whole chart.
    Q_INVOKABLE void openAll();

signals:
    void changed();

private:
    void loadChart(const core::catalog::ChartRef& chart);
    void show(const core::catalog::Chart& chart);
    void stopWaiting();

    Parts m_parts;
    std::uint64_t m_request = 0;
    bool m_pending = false;
    std::optional<core::catalog::ChartRef> m_chart;
    QList<core::Track> m_songs;
    TrackListModel m_topSongs;
};

} // namespace lmp::ui
