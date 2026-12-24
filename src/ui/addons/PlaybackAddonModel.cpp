#include "ui/addons/PlaybackAddonModel.h"

#include <QUrl>

namespace lmp::ui {

void PlaybackAddonModel::show(const QList<core::addon::PlaybackAddon>& addons)
{
    replaceRows(m_addons, addons, [](const core::addon::PlaybackAddon& addon) { return addon.id; });
}

int PlaybackAddonModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_addons.size());
}

QVariant PlaybackAddonModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const core::addon::PlaybackAddon& addon = m_addons.at(index.row());
    switch (role) {
    case AddonIdRole:
        return addon.id;
    case NameRole:
        return addon.name;
    case AddressRole:
        return QUrl(addon.baseUrl).authority();
    case EnabledRole:
        return addon.enabled;
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaybackAddonModel::roleNames() const
{
    return {{AddonIdRole, "addonId"}, {NameRole, "name"}, {AddressRole, "address"}, {EnabledRole, "switchedOn"}};
}

} // namespace lmp::ui
