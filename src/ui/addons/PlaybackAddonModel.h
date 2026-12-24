#pragma once

#include "core/addon/AddonList.h"
#include "ui/models/KeyedListModel.h"

#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// The playback addons as cards, in the order they are asked.
class PlaybackAddonModel : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.addons")

public:
    enum Role { AddonIdRole = Qt::UserRole + 1, NameRole, AddressRole, EnabledRole };

    using KeyedListModel::KeyedListModel;

    void show(const QList<core::addon::PlaybackAddon>& addons);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

private:
    QList<core::addon::PlaybackAddon> m_addons;
};

} // namespace lmp::ui
