#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <deque>
#include <vector>

#include "FakeConnectSocket.h"
#include "FakePlaybackClock.h"

// The other end of the device link for tests with several devices, following
// the rules of its protocol. Nothing arrives by itself: the test lets each
// message reach the server and each answer reach its device, so that messages
// can cross on the way.
class FakeConnectServer {
public:
    explicit FakeConnectServer(const FakePlaybackClock& clock)
        : m_clock(clock)
    {
    }

    void add(ConnectHarness& harness, const QString& deviceId) { m_devices.push_back(Device{&harness, deviceId}); }

    // Reads the oldest message on its way from a device, or lets its new connection open.
    bool receive(int index)
    {
        Device& device = m_devices.at(index);
        const FakeSocketLog& log = *device.harness->log;
        if (log.created > device.connections) {
            device.connections = log.created;
            device.read = log.sent.size();
            device.harness->socket().serverOpen();
            return true;
        }
        if (device.read >= log.sent.size()) {
            return false;
        }
        const QJsonObject message = QJsonDocument::fromJson(log.sent.at(device.read++)).object();
        handle(device, message);
        return true;
    }

    // Hands a device the oldest message on its way to it.
    bool deliver(int index)
    {
        Device& device = m_devices.at(index);
        if (device.outgoing.empty() || !device.harness->log->current) {
            return false;
        }
        const QJsonObject message = device.outgoing.front();
        device.outgoing.pop_front();
        device.harness->socket().serverSend(message);
        return true;
    }

    // The connection breaks, and what was on its way is lost.
    void breakLink(int index)
    {
        Device& device = m_devices.at(index);
        const FakeSocketLog& log = *device.harness->log;
        leave(device);
        device.outgoing.clear();
        device.connections = log.created;
        device.read = log.sent.size();
        // A connection that is still opening breaks as well.
        if (log.current) {
            log.current->serverClose(1006);
        }
    }

    // The device closed the connection itself; what it sent before still counts.
    void leaveAfterReading(int index)
    {
        while (receive(index)) {
        }
        leave(m_devices.at(index));
    }

    void keepAlive()
    {
        for (Device& device : m_devices) {
            if (device.isListed) {
                device.outgoing.push_back({{"type", "keepalive"}});
            }
        }
    }

    [[nodiscard]] const QString& activeDevice() const { return m_active; }

private:
    struct Device {
        ConnectHarness* harness = nullptr;
        QString id;
        int connections = 0;
        qsizetype read = 0;
        bool isListed = false;
        qint64 stoppedAt = 0;
        std::deque<QJsonObject> outgoing;
    };

    void handle(Device& device, const QJsonObject& message)
    {
        const QString type = message.value("type").toString();
        if (type == QLatin1StringView("hello")) {
            device.isListed = true;
            device.outgoing.push_back({{"type", "welcome"}, {"epoch", m_epoch}, {"devices", deviceList()}, {"session", session()}});
            tellDevices();
        } else if (!device.isListed) {
            return;
        } else if (type == QLatin1StringView("state")) {
            takeReport(device, message.value("epoch").toInteger(), message.value("state").toObject());
        } else if (type == QLatin1StringView("command")) {
            forward(device, message.value("command").toObject());
        } else if (type == QLatin1StringView("transfer")) {
            transfer(device, message.value("to").toString(), message.value("play").toBool());
        } else if (type == QLatin1StringView("release") && m_active == device.id) {
            nobodyPlays();
        }
    }

    void takeReport(const Device& device, qint64 epoch, const QJsonObject& state)
    {
        if (m_active == device.id) {
            // Written before it heard that it had been stopped: old news.
            if (epoch >= device.stoppedAt) {
                store(state);
                tellSession();
            }
            return;
        }
        const bool mayClaim = m_active.isEmpty() || state.value("playing").toBool();
        if (mayClaim && epoch >= m_epoch) {
            store(state);
            activate(device.id);
            tellSession();
        }
    }

    void forward(Device& sender, const QJsonObject& command)
    {
        if (Device* active = find(m_active)) {
            active->outgoing.push_back({{"type", "command"}, {"command", command}, {"from", sender.id}});
        } else {
            sender.outgoing.push_back({{"type", "error"}, {"code", "no_active_device"}});
        }
    }

    void transfer(Device& sender, const QString& to, bool play)
    {
        Device* target = find(to);
        if (!target) {
            sender.outgoing.push_back({{"type", "error"}, {"code", "unknown_device"}});
            return;
        }
        if (m_active == to) {
            forward(sender, {{"type", "play"}});
            return;
        }
        QJsonObject state = stateNow();
        if (state.value("track").toObject().isEmpty()) {
            sender.outgoing.push_back({{"type", "error"}, {"code", "nothing_to_transfer"}});
            return;
        }
        activate(to);
        target->outgoing.push_back({{"type", "takeover"}, {"epoch", m_epoch}, {"state", state}, {"play", play}});
        state["playing"] = play;
        store(state);
        tellSession();
    }

    void activate(const QString& deviceId)
    {
        ++m_epoch;
        if (Device* previous = find(m_active)) {
            previous->stoppedAt = m_epoch;
            previous->outgoing.push_back({{"type", "stop"}, {"epoch", m_epoch}});
        }
        m_active = deviceId;
        tellDevices();
    }

    void leave(Device& device)
    {
        if (!device.isListed) {
            return;
        }
        device.isListed = false;
        device.outgoing.clear();
        if (m_active == device.id) {
            nobodyPlays();
        }
        tellDevices();
    }

    void nobodyPlays()
    {
        m_active.clear();
        QJsonObject state = stateNow();
        if (!state.isEmpty()) {
            state["playing"] = false;
            store(state);
        }
        tellSession();
    }

    void store(const QJsonObject& state)
    {
        m_state = state;
        m_storedAt = m_clock.nowMilliseconds();
    }

    [[nodiscard]] QJsonObject stateNow() const
    {
        QJsonObject state = m_state;
        if (state.value("playing").toBool()) {
            state["positionSec"] = state.value("positionSec").toDouble() + static_cast<double>(ageMs()) / 1000.0;
        }
        return state;
    }

    [[nodiscard]] qint64 ageMs() const { return static_cast<qint64>(m_clock.nowMilliseconds() - m_storedAt); }

    [[nodiscard]] QJsonObject session() const
    {
        return {{"activeDeviceId", m_active.isEmpty() ? QJsonValue() : QJsonValue(m_active)},
                {"state", m_state.isEmpty() ? QJsonValue() : QJsonValue(m_state)},
                {"ageMs", ageMs()}};
    }

    [[nodiscard]] QJsonArray deviceList() const
    {
        QJsonArray list;
        for (const Device& device : m_devices) {
            if (device.isListed) {
                list.append(QJsonObject{{"deviceId", device.id}, {"name", device.id}, {"kind", "windows"}, {"active", device.id == m_active}});
            }
        }
        return list;
    }

    void tellDevices() { tellAll({{"type", "devices"}, {"devices", deviceList()}}); }
    void tellSession() { tellAll({{"type", "session"}, {"epoch", m_epoch}, {"session", session()}}); }
    void tellAll(const QJsonObject& message)
    {
        for (Device& device : m_devices) {
            if (device.isListed) {
                device.outgoing.push_back(message);
            }
        }
    }

    [[nodiscard]] Device* find(const QString& deviceId)
    {
        for (Device& device : m_devices) {
            if (device.isListed && device.id == deviceId) {
                return &device;
            }
        }
        return nullptr;
    }

    const FakePlaybackClock& m_clock;
    std::vector<Device> m_devices;
    QString m_active;
    QJsonObject m_state;
    std::uint64_t m_storedAt = 0;
    qint64 m_epoch = 0;
};
