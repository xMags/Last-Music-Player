#pragma once

#include <QFileInfo>
#include <QString>
#include <QUrl>

#include <algorithm>
#include <deque>
#include <functional>
#include <utility>

#include "platform/IAudioPlayer.h"

// Plays as a real one does: what it is told takes effect later, and it says so in order.
class SlowAudioPlayer final : public lmp::platform::IAudioPlayer {
public:
    quint64 open(const QUrl& source, bool autoplay, double startAtSeconds) override
    {
        m_source = source;
        m_state = State::Loading;
        m_wantsPlay = autoplay;
        m_position = startAtSeconds;
        m_pending.clear();
        const quint64 id = ++m_loadId;
        later(id, [this, id]() {
            emit durationChanged(id, Duration);
            report(id, m_wantsPlay ? State::Playing : State::Paused);
        });
        return id;
    }
    void play() override { setWantsPlay(true); }
    void pause() override { setWantsPlay(false); }
    void seek(double seconds) override { m_position = seconds; }
    void stop() override
    {
        m_pending.clear();
        m_state = State::Idle;
    }
    void setVolume(double) override {}
    void setOutputDevice(const QString&) override {}
    [[nodiscard]] quint64 currentLoadId() const override { return m_loadId; }
    [[nodiscard]] State state() const override { return m_state; }

    // Lets the oldest thing it was told take effect.
    bool work()
    {
        if (m_pending.empty()) {
            return false;
        }
        const std::function<void()> next = std::move(m_pending.front());
        m_pending.pop_front();
        next();
        return true;
    }

    // Plays on for a while, but never to the end.
    void playFor(double seconds)
    {
        if (m_state == State::Playing) {
            m_position = std::min(Duration - 1.0, m_position + seconds);
            emit positionChanged(m_loadId, m_position);
        }
    }

    void end()
    {
        if (m_state == State::Playing) {
            emit positionChanged(m_loadId, Duration);
            report(m_loadId, State::Ended);
        }
    }

    void fail()
    {
        if (m_state == State::Idle || m_state == State::Error) {
            return;
        }
        m_pending.clear();
        const quint64 id = m_loadId;
        emit errorOccurred(id, ErrorKind::Decode, QStringLiteral("unreadable"));
        report(id, State::Error);
    }

    [[nodiscard]] QString openTitle() const { return QFileInfo(m_source.toLocalFile()).completeBaseName(); }

private:
    static constexpr double Duration = 200.0;

    void later(quint64 id, std::function<void()> action)
    {
        m_pending.push_back([this, id, action = std::move(action)]() {
            if (id == m_loadId) {
                action();
            }
        });
    }

    void setWantsPlay(bool wantsPlay)
    {
        m_wantsPlay = wantsPlay;
        if (m_state == State::Loading || m_state == State::Idle || m_state == State::Error) {
            return;
        }
        const quint64 id = m_loadId;
        later(id, [this, id, wantsPlay]() { report(id, wantsPlay ? State::Playing : State::Paused); });
    }

    void report(quint64 id, State state)
    {
        if (id == m_loadId) {
            m_state = state;
            emit stateChanged(id, state);
        }
    }

    QUrl m_source;
    std::deque<std::function<void()>> m_pending;
    quint64 m_loadId = 0;
    State m_state = State::Idle;
    bool m_wantsPlay = false;
    double m_position = 0.0;
};
