#include "ui/broadcasts/StationStopModel.h"

#include "ui/images/PlaceholderArtImageProvider.h"

#include <QLatin1StringView>
#include <QUrl>

#include <algorithm>

namespace lmp::ui {

namespace {

// For a sound whose radio already stands for another one on the dial.
constexpr int kOtherColours = 2;

// The radio with a heart, in the colour of hearts.
constexpr QLatin1StringView kSavedRadio{"romance"};
constexpr QRgb kSavedEdge = 0xFF8A1636;
constexpr QRgb kSavedMiddle = 0xFFF2718C;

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
        return row.name;
    case PictureRole:
        return QUrl(PlaceholderArtImageProvider::radioSource(row.radio));
    case EdgeRole:
        return row.colours.edge;
    case MiddleRole:
        return row.colours.middle;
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
        if (stop.isSaved) {
            rows.append(savedRow());
            continue;
        }
        RadioLook look = radioLookOf(stop.sound);
        const bool isTaken = std::ranges::any_of(rows, [&look](const Row& row) { return row.radio == look.radio; });
        if (isTaken) {
            look.colours = kOtherColours;
        }
        rows.append(rowOf(stop.sound, look));
    }

    const int before = count();
    const QStringList namesBefore = names();
    replaceRows(m_rows, rows, [](const Row& row) { return row.key; });
    if (count() != before) {
        emit countChanged();
    }
    if (names() != namesBefore) {
        emit namesChanged();
    }
}

QStringList StationStopModel::names() const
{
    QStringList names;
    for (const Row& row : m_rows) {
        names.append(row.name);
    }
    return names;
}

StationStopModel::Row StationStopModel::savedRow()
{
    return {.key = QStringLiteral("saved"),
            .name = tr("Your stations"),
            .radio = kSavedRadio,
            .colours = {.edge = QColor(kSavedEdge), .middle = QColor(kSavedMiddle)}};
}

StationStopModel::Row StationStopModel::rowOf(core::stations::Sound sound, const RadioLook& look)
{
    return {.key = QString::number(static_cast<int>(sound)),
            .name = sound == core::stations::Sound::Unknown ? tr("Popular") : core::stations::soundName(sound),
            .radio = look.radio,
            .colours = radioColoursOf(look)};
}

} // namespace lmp::ui
