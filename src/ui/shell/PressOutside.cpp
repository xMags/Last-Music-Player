#include "ui/shell/PressOutside.h"

#include <QMouseEvent>
#include <QQuickWindow>

namespace lmp::ui {

namespace {

[[nodiscard]] bool holds(const QQuickItem* item, QPointF scenePosition)
{
    return item != nullptr && item->isVisible() && item->contains(item->mapFromScene(scenePosition));
}

} // namespace

PressOutside::PressOutside(QObject* parent)
    : QObject(parent)
{
}

void PressOutside::setField(QQuickItem* field)
{
    if (m_field == field) {
        return;
    }
    if (m_field) {
        disconnect(m_field, nullptr, this, nullptr);
    }
    m_field = field;
    if (m_field) {
        connect(m_field, &QQuickItem::windowChanged, this, &PressOutside::watchWindow);
    }
    watchWindow();
    emit fieldChanged();
}

void PressOutside::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    m_active = active;
    watchWindow();
    emit activeChanged();
}

void PressOutside::watchWindow()
{
    QQuickWindow* window = m_active && m_field ? m_field->window() : nullptr;
    if (window == m_window) {
        return;
    }
    if (m_window) {
        m_window->removeEventFilter(this);
    }
    m_window = window;
    if (m_window) {
        m_window->installEventFilter(this);
    }
}

bool PressOutside::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_window && event->type() == QEvent::MouseButtonPress) {
        const QPointF position = static_cast<QMouseEvent*>(event)->scenePosition();
        if (!holds(m_field, position) && !holds(m_companion, position)) {
            QMetaObject::invokeMethod(this, &PressOutside::pressed, Qt::QueuedConnection);
        }
    }
    return QObject::eventFilter(watched, event);
}

} // namespace lmp::ui
