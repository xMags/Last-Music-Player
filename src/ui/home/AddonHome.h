#pragma once

#include "ui/home/HomeListModels.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

namespace lmp::core {
class TrackActions;
}

namespace lmp::core::addon {
class AddonHomeRows;
}

namespace lmp::ui {

class TrackListModel;

// The part of Home that the user's playback addons fill: their rows of songs,
// as song shelves. Empty until an addon answers.
//
// GUI thread only.
class AddonHome final : public QObject {
    Q_OBJECT

public:
    // Both outlive this object; `actions` knows which songs are liked. A shelf
    // shows the first `shelfLength` songs of its row.
    AddonHome(core::addon::AddonHomeRows& rows, core::TrackActions& actions, qsizetype shelfLength,
              QObject* parent = nullptr);

    // Asks the addons whose rows are old; changed() follows.
    void load();

    // The rows as sections, in Home's order.
    [[nodiscard]] QList<HomeSectionListModel::Section> sections() const;
    // The songs of a row; null for another key.
    [[nodiscard]] TrackListModel* songs(const QString& key) const { return m_shelves.value(key); }
    [[nodiscard]] QList<TrackListModel*> shelves() const { return m_shelves.values(); }

signals:
    void changed();

private:
    void readRows();

    core::addon::AddonHomeRows& m_rows;
    core::TrackActions& m_actions;
    qsizetype m_shelfLength;
    // By the row's key. Children of this object: QML would take over, and
    // delete, a model without a parent that a function hands it.
    QHash<QString, TrackListModel*> m_shelves;
};

} // namespace lmp::ui
