#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

class QQuickWindow;

namespace lmp::ui {

// Tells a text field that something else in its window was pressed. Pages,
// bars and buttons take no keyboard focus from a click, so without it the
// caret would go on blinking in the field.
//
// `pressed` comes after the press has reached its target, which may have
// moved focus already. GUI thread only.
class PressOutside : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QQuickItem* field READ field WRITE setField NOTIFY fieldChanged FINAL)
    // What belongs to the field without lying in it, such as a list under it.
    Q_PROPERTY(QQuickItem* companion MEMBER m_companion NOTIFY companionChanged FINAL)
    // Whether presses are watched for, as while the field has focus.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)

public:
    explicit PressOutside(QObject* parent = nullptr);

    [[nodiscard]] QQuickItem* field() const { return m_field; }
    void setField(QQuickItem* field);
    [[nodiscard]] bool active() const { return m_active; }
    void setActive(bool active);

    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void fieldChanged();
    void companionChanged();
    void activeChanged();
    void pressed();

private:
    void watchWindow();

    QPointer<QQuickItem> m_field;
    QPointer<QQuickItem> m_companion;
    QPointer<QQuickWindow> m_window;
    bool m_active = false;
};

} // namespace lmp::ui
