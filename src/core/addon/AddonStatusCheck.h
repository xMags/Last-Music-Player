#pragma once

#include "core/addon/AddonClient.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QtGlobal>

#include <chrono>
#include <functional>

namespace lmp::core::addon {

class AddonList;

enum class AddonStatus {
    // Not asked yet, or only just.
    Unknown,
    // Asked, and slow to answer.
    Checking,
    Ready,
    // No answer, or not one of an addon this app can use.
    Unreachable,
    // It refuses the key, or no key is stored for it.
    WrongKey,
};

// Whether the addons that are switched on answer, for a page that shows it.
// Their answers also bring the list's abilities and logos up to date.
// Asks only while active: when it becomes so and when the list changes, each
// addon at most once every MinimumInterval, unless its key changed. Becoming
// inactive ends every question at once: an answer still to come is dropped
// and nothing more is sent.
//
// GUI thread only.
class AddonStatusCheck final : public QObject {
    Q_OBJECT

public:
    using Clock = std::function<std::chrono::steady_clock::time_point()>;

    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        Clock now = &std::chrono::steady_clock::now;
    };

    static constexpr std::chrono::seconds MinimumInterval{30};
    // Most addons answer sooner; Checking would only flash up.
    static constexpr std::chrono::milliseconds CheckingDelay{500};

    // Every dependency must outlive this object.
    explicit AddonStatusCheck(Dependencies dependencies, QObject* parent = nullptr);

    void setActive(bool active);
    [[nodiscard]] AddonStatus status(const QString& addonId) const;
    // Asks one addon now, however recently it was asked.
    void askAgain(const QString& addonId);

signals:
    // The status of at least one addon.
    void changed();

private:
    struct Entry {
        AddonStatus status = AddonStatus::Unknown;
        QString key;
        std::chrono::steady_clock::time_point askedAt;
        // The question under way; 0 when there is none.
        quint64 question = 0;
    };

    void update();
    // Removed addons, and questions to those switched off meanwhile.
    void forgetNoLongerAsked();
    void askWhereDue();
    [[nodiscard]] bool isDue(const AddonConnection& connection) const;
    void ask(const AddonConnection& connection);
    void checkKey(const AddonConnection& connection, AddonAbilities abilities, quint64 question);
    void finish(const QString& addonId, AddonStatus status);
    void show(const QString& addonId, AddonStatus status);
    [[nodiscard]] bool isUnderWay(const QString& addonId, quint64 question) const;

    Dependencies m_deps;
    bool m_active = false;
    quint64 m_lastQuestion = 0;
    // By the addon's id.
    QHash<QString, Entry> m_entries;
};

} // namespace lmp::core::addon
