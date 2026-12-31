#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <mutex>

class QQuickWindow;

namespace lmp::app {

// Measures how smoothly the window draws (the Debug build's --measure). It walks
// through steps such as "home", "scroll" or "hover", watches every frame of each
// and logs the slow ones, with what the app holds on to after it. Input goes to
// the window alone, never to the desktop.
class SmoothnessProbe : public QObject {
public:
    using ViewOpener = std::function<void(const QString& view)>;

    // `steps` run in order: "wheel", "scroll", "up", "hover", "resize", "wait", "back",
    // "click-<x>-<y>", "right-<x>-<y>" in window coordinates, or the name of a view
    // for `openView`.
    SmoothnessProbe(QQuickWindow& window, QStringList steps, ViewOpener openView, QObject* parent);

    void start();

private:
    struct Frame {
        qint64 shownAt = 0;
        // Preparing the frame's items, while the interface waits, and drawing it.
        qint64 preparing = 0;
        qint64 drawing = 0;
    };

    void runNextStep();
    void perform(const QString& step);
    void report(const QString& step);

    void turnWheel(int notches, int angle);
    void sweepPointer();
    void resizeWindow();
    void click(const QString& place, Qt::MouseButton button);
    void movePointer(const QPointF& place);

    void watchFrames();
    void watchInterface();

    QQuickWindow& m_window;
    QStringList m_steps;
    ViewOpener m_openView;
    QElapsedTimer m_clock;

    // Written by the thread that draws.
    std::mutex m_framesLock;
    QList<Frame> m_frames;
    Frame m_frame;
    qint64 m_syncStarted = 0;
    qint64 m_drawStarted = 0;

    // How long the interface was busy at a stretch, longest matters most.
    qint64 m_awakeSince = 0;
    qint64 m_stepStarted = 0;
    QList<qint64> m_busy;
};

} // namespace lmp::app
