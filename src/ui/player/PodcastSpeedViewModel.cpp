#include "ui/player/PodcastSpeedViewModel.h"

#include "core/playback/PodcastSpeed.h"

#include <QLocale>

namespace lmp::ui {

namespace {

[[nodiscard]] QString textOf(double speed)
{
    return QLocale().toString(speed, 'g', 2) + QStringLiteral("×");
}

} // namespace

PodcastSpeedViewModel::PodcastSpeedViewModel(core::PodcastSpeed& speed, QObject* parent)
    : QObject(parent)
    , m_speed(speed)
{
    connect(&m_speed, &core::PodcastSpeed::changed, this, &PodcastSpeedViewModel::changed);
}

QString PodcastSpeedViewModel::text() const
{
    return textOf(m_speed.speed());
}

void PodcastSpeedViewModel::prepareMenu()
{
    QList<MenuItemListModel::Item> items;
    for (const double choice : core::PodcastSpeed::Choices) {
        const bool isInUse = choice == m_speed.speed();
        items.append({.id = QString::number(choice),
                      .label = choice == core::PodcastSpeed::Normal ? tr("Normal") : textOf(choice),
                      .iconName = isInUse ? QStringLiteral("check") : QString()});
    }
    m_menu.setItems(std::move(items));
}

void PodcastSpeedViewModel::choose(const QString& itemId)
{
    m_speed.setSpeed(itemId.toDouble());
}

} // namespace lmp::ui
