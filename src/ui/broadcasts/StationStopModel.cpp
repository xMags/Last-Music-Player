#include "ui/broadcasts/StationStopModel.h"

#include "ui/images/PlaceholderArtImageProvider.h"

#include <QUrl>

#include <algorithm>

namespace lmp::ui {

namespace {

// For a sound whose radio already stands for another one on the dial.
constexpr int kOtherColours = 2;

} // namespace

StationStopModel::StationStopModel(QObject* parent)
    : KeyedListModel(parent)
{
}

int StationStopModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant StationStopModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const Row& row = m_rows.at(index.row());
    switch (role) {
    case NameRole:
        return row.sound == core::stations::Sound::Unknown ? tr("Popular") : core::stations::soundName(row.sound);
    case PictureRole:
        return QUrl(PlaceholderArtImageProvider::radioSource(row.look.radio));
    case EdgeRole:
        return radioColoursOf(row.look).edge;
    case MiddleRole:
        return radioColoursOf(row.look).middle;
    default:
        return {};
    }
}

QHash<int, QByteArray> StationStopModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {PictureRole, "picture"},
        {EdgeRole, "edge"},
        {MiddleRole, "middle"},
    };
}

void StationStopModel::setStops(const QList<StationStop>& stops)
{
    QList<Row> rows;
    for (const StationStop& stop : stops) {
        RadioLook look = radioLookOf(stop.sound);
        const bool isTaken = std::ranges::any_of(rows, [&look](const Row& row) { return row.look.radio == look.radio; });
        if (isTaken) {
            look.colours = kOtherColours;
        }
        rows.append({.sound = stop.sound, .look = look});
    }

    const int before = count();
    replaceRows(m_rows, rows, [](const Row& row) { return QString::number(static_cast<int>(row.sound)); });
    if (count() != before) {
        emit countChanged();
    }
}

} // namespace lmp::ui
