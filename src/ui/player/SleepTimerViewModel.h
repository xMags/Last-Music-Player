#pragma once

#include "ui/menus/MenuItemListModel.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::core {
class SleepTimer;
}

namespace lmp::ui {

class PlayerBarViewModel;

// The bar and full-screen player share the same choice and countdown.
class SleepTimerViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.playerBar.sleepTimer")

    Q_PROPERTY(bool active READ active NOTIFY choiceChanged FINAL)
    Q_PROPERTY(QString remaining READ remaining NOTIFY timeChanged FINAL)
    Q_PROPERTY(QString description READ description NOTIFY timeChanged FINAL)
    Q_PROPERTY(lmp::ui::MenuItemListModel* menu READ menu CONSTANT FINAL)

public:
    SleepTimerViewModel(core::SleepTimer& timer, PlayerBarViewModel& player);

    [[nodiscard]] bool active() const;
    [[nodiscard]] QString remaining() const;
    [[nodiscard]] QString description() const;
    [[nodiscard]] MenuItemListModel* menu() { return &m_menu; }

    Q_INVOKABLE void prepareMenu();
    Q_INVOKABLE void choose(const QString& id);

signals:
    void choiceChanged();
    void timeChanged();

private:
    core::SleepTimer& m_timer;
    PlayerBarViewModel& m_player;
    MenuItemListModel m_menu;
};

} // namespace lmp::ui
