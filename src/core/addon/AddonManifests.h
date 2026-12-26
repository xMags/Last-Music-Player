#pragma once

#include "core/addon/AddonClient.h"

#include <QHash>
#include <QObject>
#include <QString>

#include <chrono>
#include <cstdint>

namespace lmp::core {
class PlaybackClock;
namespace mode {
class ModeService;
} // namespace mode
} // namespace lmp::core

namespace lmp::core::addon {

class AddonList;

// Keeps what the list says of each addon, its abilities and logo, as the
// addon says it now: its owner may switch an ability off for one key. Every
// addon in use is asked once when it is added, gets another key or the app
// starts, and again by refresh() once RefreshInterval has passed.
//
// GUI thread only.
class AddonManifests final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        mode::ModeService& mode;
        PlaybackClock& clock;
    };

    static constexpr std::chrono::milliseconds RefreshInterval{std::chrono::minutes(15)};

    // Every dependency must outlive this object.
    explicit AddonManifests(Dependencies dependencies, QObject* parent = nullptr);

    // Asks the addons that are due, in Addons mode only.
    void refresh();
    // The addon refused something it had offered: it is asked at the next
    // refresh(), however recently that was.
    void doubt(const QString& addonId);

private:
    struct Asked {
        QString key;
        std::uint64_t at = 0;
    };

    [[nodiscard]] bool isDue(const AddonConnection& connection) const;
    void ask(const AddonConnection& connection);

    Dependencies m_deps;
    // By the addon's id.
    QHash<QString, Asked> m_asked;
};

} // namespace lmp::core::addon
