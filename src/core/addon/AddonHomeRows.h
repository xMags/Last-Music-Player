#pragma once

#include "core/addon/AddonHomeAnswer.h"
#include "core/addon/AddonList.h"
#include "core/async/Result.h"
#include "core/model/Track.h"

#include <QHash>
#include <QLatin1StringView>
#include <QList>
#include <QObject>
#include <QString>

#include <chrono>
#include <cstdint>
#include <optional>

namespace lmp::core {
class PlaybackClock;
namespace mode {
class ModeService;
} // namespace mode
} // namespace lmp::core

namespace lmp::core::addon {

// A row of songs an addon has for Home.
struct AddonHomeRow {
    // Stays the same from one answer to the next.
    QString key;
    QString title;
    QString addonName;
    QList<Track> songs;
};

// The rows the user's addons have for Home, in Addons mode only: those of the
// addons switched on, in the addons' order. Every addon is asked on its own,
// so a slow or dead one holds up nothing and just has no rows. The rows are
// kept in memory until the addon is switched off or removed, or another music
// source comes into use.
//
// GUI thread only.
class AddonHomeRows final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        mode::ModeService& mode;
        PlaybackClock& clock;
    };

    static constexpr std::chrono::milliseconds RefreshInterval{std::chrono::minutes(15)};
    // How every row's key starts; no other section of Home does.
    static constexpr QLatin1StringView KeyPrefix{"addon:"};

    // Every dependency must outlive this object.
    explicit AddonHomeRows(Dependencies dependencies, QObject* parent = nullptr);

    // Asks the addons whose rows are older than RefreshInterval; changed()
    // follows each answer.
    void load();

    // Rows of two addons with the same title carry the addon's name in it.
    [[nodiscard]] QList<AddonHomeRow> rows() const;
    // Nothing when it is gone.
    [[nodiscard]] std::optional<AddonHomeRow> row(const QString& key) const;

signals:
    void changed();

private:
    enum class Ask { WhenOld, Now };

    // What is known of one addon that is switched on.
    struct Known {
        // On the clock; 0 when it was not asked.
        std::uint64_t rowsAskedAt = 0;
        std::uint64_t manifestAskedAt = 0;
        // The addon said this run whether it has rows.
        bool manifestRead = false;
        // An answer to an earlier request is dropped.
        std::uint64_t request = 0;
        QList<AddonRow> rows;
    };

    void ask(Ask when);
    void askForRows(const AddonConnection& connection);
    void takeRows(const QString& addonId, std::uint64_t request, const Result<QList<AddonRow>>& rows);
    void askWhetherItHasRows(const PlaybackAddon& addon);
    void followList();
    void followMode();
    [[nodiscard]] bool inUse() const;
    [[nodiscard]] bool isOld(std::uint64_t askedAt) const;

    Dependencies m_deps;
    // By the addon's id.
    QHash<QString, Known> m_known;
    std::uint64_t m_lastRequest = 0;
};

} // namespace lmp::core::addon
