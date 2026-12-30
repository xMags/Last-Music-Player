#pragma once

#include <QRectF>

#include <utility>

#include "platform/IWindowChrome.h"

namespace lmp::test {

// A window frame that does nothing but keep where the caption buttons are.
class FakeWindowChrome final : public platform::IWindowChrome {
public:
    bool attach(quintptr) override { return true; }
    void setDarkFrame(bool) override {}
    bool setBackdrop(platform::WindowBackdrop) override { return false; }
    bool backdropActive() const override { return false; }
    void setDragStripHeight(qreal) override {}
    void setCaptionButtons(const QRectF& minimize, const QRectF& maximize, const QRectF& close) override
    {
        minimizeButton = minimize;
        maximizeButton = maximize;
        closeButton = close;
    }
    void setStripControls(const QList<QRectF>&) override {}
    void minimize() override {}
    void toggleMaximize() override {}
    void close() override {}
    bool maximized() const override { return false; }
    bool active() const override { return true; }
    bool maximizeHovered() const override { return false; }
    bool maximizePressed() const override { return false; }
    bool moving() const override { return false; }
    void setStateHandler(StateHandler handler) override { m_handler = std::move(handler); }

    QRectF minimizeButton;
    QRectF maximizeButton;
    QRectF closeButton;

private:
    StateHandler m_handler;
};

} // namespace lmp::test
