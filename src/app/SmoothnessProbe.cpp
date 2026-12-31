#include "app/SmoothnessProbe.h"

#include "app/MemoryUse.h"

#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>
#include <utility>

namespace lmp::app {

namespace {

constexpr int StepMs = 1800;
constexpr int SettleMs = 700;
constexpr int NotchAngle = 120;
constexpr qint64 NanosecondsPerMillisecond = 1'000'000;

double milliseconds(qint64 nanoseconds)
{
    return static_cast<double>(nanoseconds) / NanosecondsPerMillisecond;
}

} // namespace

SmoothnessProbe::SmoothnessProbe(QQuickWindow& window, QStringList steps, ViewOpener openView, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_steps(std::move(steps))
    , m_openView(std::move(openView))
{
    m_clock.start();
}

void SmoothnessProbe::start()
{
    qInfo("screen %.0f Hz", m_window.screen()->refreshRate());
    watchFrames();
    watchInterface();
    runNextStep();
}

void SmoothnessProbe::watchFrames()
{
    // Called by the thread that draws, one after the other.
    connect(&m_window, &QQuickWindow::beforeSynchronizing, this,
            [this]() { m_syncStarted = m_clock.nsecsElapsed(); }, Qt::DirectConnection);
    connect(&m_window, &QQuickWindow::afterSynchronizing, this,
            [this]() { m_frame.preparing = m_clock.nsecsElapsed() - m_syncStarted; }, Qt::DirectConnection);
    connect(&m_window, &QQuickWindow::beforeRendering, this,
            [this]() { m_drawStarted = m_clock.nsecsElapsed(); }, Qt::DirectConnection);
    connect(&m_window, &QQuickWindow::afterRendering, this,
            [this]() { m_frame.drawing = m_clock.nsecsElapsed() - m_drawStarted; }, Qt::DirectConnection);
    connect(
        &m_window, &QQuickWindow::frameSwapped, this,
        [this]() {
            m_frame.shownAt = m_clock.nsecsElapsed();
            const std::scoped_lock lock(m_framesLock);
            m_frames.append(m_frame);
        },
        Qt::DirectConnection);
}

void SmoothnessProbe::watchInterface()
{
    const QAbstractEventDispatcher* events = QCoreApplication::eventDispatcher();
    connect(events, &QAbstractEventDispatcher::awake, this, [this]() { m_awakeSince = m_clock.nsecsElapsed(); });
    connect(events, &QAbstractEventDispatcher::aboutToBlock, this,
            [this]() { m_busy.append(m_clock.nsecsElapsed() - m_awakeSince); });
}

void SmoothnessProbe::runNextStep()
{
    if (m_steps.isEmpty()) {
        QCoreApplication::quit();
        return;
    }
    const QString step = m_steps.takeFirst();
    {
        const std::scoped_lock lock(m_framesLock);
        m_frames.clear();
    }
    m_busy.clear();
    m_stepStarted = m_clock.nsecsElapsed();
    perform(step);
    m_busy.append(m_clock.nsecsElapsed() - m_stepStarted);
    QTimer::singleShot(StepMs, this, [this, step]() {
        report(step);
        QTimer::singleShot(SettleMs, this, [this]() { runNextStep(); });
    });
}

void SmoothnessProbe::perform(const QString& step)
{
    if (step == QLatin1StringView("wait")) {
        return;
    }
    if (step == QLatin1StringView("scroll")) {
        turnWheel(14, -NotchAngle);
        return;
    }
    if (step == QLatin1StringView("up")) {
        turnWheel(14, NotchAngle);
        return;
    }
    if (step == QLatin1StringView("hover")) {
        sweepPointer();
        return;
    }
    if (step == QLatin1StringView("resize")) {
        resizeWindow();
        return;
    }
    if (step == QLatin1StringView("back")) {
        click(QStringLiteral("700-500"), Qt::BackButton);
        return;
    }
    if (constexpr QLatin1StringView prefix("click-"); step.startsWith(prefix)) {
        click(step.sliced(prefix.size()), Qt::LeftButton);
        return;
    }
    if (constexpr QLatin1StringView prefix("right-"); step.startsWith(prefix)) {
        click(step.sliced(prefix.size()), Qt::RightButton);
        return;
    }
    m_openView(step);
}

void SmoothnessProbe::turnWheel(int notches, int angle)
{
    // As fast as a finger turns a wheel.
    constexpr int NotchGapMs = 70;
    for (int notch = 0; notch < notches; ++notch) {
        QTimer::singleShot(notch * NotchGapMs, this, [this, angle]() {
            const QPointF at(m_window.width() * 0.5, m_window.height() * 0.55);
            QWheelEvent wheel(at, m_window.mapToGlobal(at), QPoint(), QPoint(0, angle), Qt::NoButton, Qt::NoModifier,
                              Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&m_window, &wheel);
        });
    }
}

void SmoothnessProbe::sweepPointer()
{
    constexpr int Moves = 180;
    constexpr int MoveGapMs = 8;
    for (int move = 0; move < Moves; ++move) {
        QTimer::singleShot(move * MoveGapMs, this, [this, move]() {
            const double way = static_cast<double>(move) / Moves;
            movePointer({m_window.width() * (0.22 + 0.75 * way), m_window.height() * (0.3 + 0.4 * way)});
        });
    }
}

void SmoothnessProbe::resizeWindow()
{
    constexpr int Changes = 80;
    constexpr int ChangeGapMs = 16;
    const int width = m_window.width();
    for (int change = 0; change < Changes; ++change) {
        const int narrower = std::min(change, Changes - 1 - change) * 6;
        QTimer::singleShot(change * ChangeGapMs, this,
                           [this, width, narrower]() { m_window.setWidth(width - narrower); });
    }
}

void SmoothnessProbe::click(const QString& place, Qt::MouseButton button)
{
    const QStringList numbers = place.split(QLatin1Char('-'));
    const QPointF at(numbers.value(0).toDouble(), numbers.value(1).toDouble());
    movePointer(at);
    QMouseEvent down(QEvent::MouseButtonPress, at, m_window.mapToGlobal(at), button, button, Qt::NoModifier);
    QCoreApplication::sendEvent(&m_window, &down);
    QTimer::singleShot(60, this, [this, at, button]() {
        QMouseEvent up(QEvent::MouseButtonRelease, at, m_window.mapToGlobal(at), button, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&m_window, &up);
    });
}

void SmoothnessProbe::movePointer(const QPointF& place)
{
    QMouseEvent move(QEvent::MouseMove, place, m_window.mapToGlobal(place), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&m_window, &move);
}

void SmoothnessProbe::report(const QString& step)
{
    QList<Frame> frames;
    {
        const std::scoped_lock lock(m_framesLock);
        frames.swap(m_frames);
    }
    QList<double> gaps;
    double longestPreparing = 0;
    double longestDrawing = 0;
    for (qsizetype index = 0; index < frames.size(); ++index) {
        longestPreparing = std::max(longestPreparing, milliseconds(frames[index].preparing));
        longestDrawing = std::max(longestDrawing, milliseconds(frames[index].drawing));
        if (index > 0) {
            gaps.append(milliseconds(frames[index].shownAt - frames[index - 1].shownAt));
        }
    }
    std::ranges::sort(gaps);
    std::ranges::sort(m_busy, std::greater());

    // More than one and a half frames late is a stutter an eye can catch.
    const double frameMs = 1000 / m_window.screen()->refreshRate();
    const auto late = std::ranges::count_if(gaps, [frameMs](double gap) { return gap > frameMs * 1.5; });
    const double usual = gaps.isEmpty() ? 0 : gaps[gaps.size() / 2];
    QStringList busiest;
    for (const qint64 stretch : std::as_const(m_busy).first(std::min<qsizetype>(4, m_busy.size()))) {
        busiest.append(QString::number(milliseconds(stretch), 'f', 1));
    }
    qInfo("%-24s frames %4d late %3d usual %5.1f longest %6.1f | prepare %5.1f draw %5.1f | busy %s | %s",
          qPrintable(step),
          static_cast<int>(frames.size()), static_cast<int>(late), usual, gaps.isEmpty() ? 0 : gaps.last(),
          longestPreparing, longestDrawing, qPrintable(busiest.join(QLatin1Char(' '))),
          qPrintable(MemoryUse::now(m_window).text()));
}

} // namespace lmp::app
