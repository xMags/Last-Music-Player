#pragma once

#include "ui/home/HomeListModels.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::core {
class TrackActions;
}

namespace lmp::core::addon {
struct AddonHomeRow;
} // namespace lmp::core::addon

namespace lmp::ui {

class CatalogCardModel;
class TrackListModel;

// The part of Home that holds the rows of the user's playback addons which fit
// none of the app's own categories: shelves of songs, or of albums, artists or
// playlists. Empty until an addon answers.
//
// GUI thread only.
class AddonHome final : public QObject {
    Q_OBJECT

public:
    using Rows = std::function<QList<core::addon::AddonHomeRow>()>;

    // `actions` knows which songs are liked and outlives this object, as does
    // what `rows` reads. A shelf shows the first `shelfLength` entries of its
    // row.
    AddonHome(Rows rows, core::TrackActions& actions, qsizetype shelfLength, QObject* parent = nullptr);

    // The rows are others now; changed() follows.
    void readRows();

    // The rows as sections, in Home's order; those still to come as places.
    [[nodiscard]] QList<HomeSectionListModel::Section> sections() const;
    // The songs of a row; null for another key and for a row of cards.
    [[nodiscard]] TrackListModel* songs(const QString& key) const { return m_shelves.value(key).songs; }
    // The cards of a row; null for another key and for a row of songs.
    [[nodiscard]] CatalogCardModel* cards(const QString& key) const { return m_shelves.value(key).cards; }
    [[nodiscard]] QList<TrackListModel*> songShelves() const;
    [[nodiscard]] bool isEmpty() const { return m_shelves.isEmpty(); }

signals:
    void changed();

private:
    // One of the two. Children of this object: QML would take over, and
    // delete, a model without a parent that a function hands it.
    struct Models {
        TrackListModel* songs = nullptr;
        CatalogCardModel* cards = nullptr;
    };

    [[nodiscard]] Models modelsFor(const core::addon::AddonHomeRow& row, const Models& shown);

    Rows m_rows;
    core::TrackActions& m_actions;
    qsizetype m_shelfLength;
    // By the row's key.
    QHash<QString, Models> m_shelves;
};

} // namespace lmp::ui
