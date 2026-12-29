#include "ui/motion/CoverFlight.h"

#include <QElapsedTimer>

namespace lmp::ui {

namespace {

[[nodiscard]] qint64 steadyNow()
{
    static QElapsedTimer clock = []() {
        QElapsedTimer timer;
        timer.start();
        return timer;
    }();
    return clock.elapsed();
}

} // namespace

CoverFlight::CoverFlight(std::function<qint64()> now, QObject* parent)
    : QObject(parent)
    , m_now(now ? std::move(now) : std::function<qint64()>(&steadyNow))
{
}

void CoverFlight::setLanding(QObject* item)
{
    if (m_landing == item) {
        return;
    }
    m_landing = item;
    emit landingChanged();
}

void CoverFlight::notePress(const QRectF& sceneRect, const QUrl& source, const QString& artworkId, bool round)
{
    note({.rect = sceneRect, .source = source, .artworkId = artworkId, .round = round});
}

void CoverFlight::noteSilkPress(const QRectF& sceneRect, const SilkLook& look)
{
    note({.rect = sceneRect, .silk = look});
}

void CoverFlight::note(Press press)
{
    if (press.rect.width() < MinimumSide || press.rect.height() < MinimumSide) {
        m_press.reset();
        return;
    }
    press.at = m_now();
    m_press = std::move(press);
}

void CoverFlight::headerShown(QObject* cover)
{
    if (cover == nullptr || !m_press) {
        return;
    }
    const Press press = *m_press;
    if (m_now() - press.at > PressWindowMs) {
        m_press.reset();
        return;
    }
    if (press.silk) {
        emit silkFlightWanted(press.rect, *press.silk, cover);
        return;
    }
    emit flightWanted(press.rect, press.source, press.artworkId, press.round, cover);
}

void CoverFlight::tookOff()
{
    m_press.reset();
}

} // namespace lmp::ui
