#pragma once

#include "ui/menus/MenuItemListModel.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::core {
class PodcastSpeed;
}

namespace lmp::ui {

// The button for how fast podcast episodes play, and its menu (App.podcastSpeed).
//
// GUI thread only.
class PodcastSpeedViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.podcastSpeed")

    // Such as "1.2×".
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::MenuItemListModel* menu READ menu CONSTANT FINAL)

public:
    // `speed` outlives this.
    explicit PodcastSpeedViewModel(core::PodcastSpeed& speed, QObject* parent = nullptr);

    [[nodiscard]] QString text() const;
    [[nodiscard]] MenuItemListModel* menu() { return &m_menu; }

    // Fills the menu, with a mark at the speed in use.
    Q_INVOKABLE void prepareMenu();
    Q_INVOKABLE void choose(const QString& itemId);

signals:
    void changed();

private:
    core::PodcastSpeed& m_speed;
    MenuItemListModel m_menu;
};

} // namespace lmp::ui
