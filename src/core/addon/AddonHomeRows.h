#pragma once

#include "core/addon/AddonClient.h"
#include "core/addon/AddonHomeAnswer.h"
#include "core/addon/AddonList.h"
#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"

#include <QFuture>
#include <QHash>
#include <QLatin1StringView>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace lmp::core {
class PlaybackClock;
class PlaybackTimer;
namespace mode {
class ModeService;
} // namespace mode
} // namespace lmp::core

namespace lmp::core::addon {

// A row of an addon's own for Home: of songs, or of albums, artists or
// playlists.
struct AddonHomeRow {
    // Stays the same from one answer to the next.
    QString key;
    QString title;
    QString addonName;
    catalog::Shelf shelf;
    // Its entries are still being looked for: the shelf has none yet.
    bool isToCome = false;
};

// What the user's addons have for Home, in Addons mode only: rows, and tiles
// for moods, genres and decades. Rows in one of the app's categories are for
// HomeLists; the others are shown as they come, in the addons' order. Every
// addon is asked on its own, so a slow or dead one holds up nothing: it keeps
// what it had, or has nothing. Answers are kept in memory until the addon is
// switched off or removed, or another music source comes into use.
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
        // Whose listeners Home is for; the whole world's without it.
        std::function<AddonAudience()> audience = {};
    };

    static constexpr std::chrono::milliseconds RefreshInterval{std::chrono::minutes(15)};
    // An addon that failed is asked again by itself, each time after twice the
    // wait, up to RefreshInterval: it may only have started after the app.
    static constexpr std::chrono::milliseconds FirstRetryAfter{std::chrono::seconds(30)};
    // How every row's key starts, and every tile's; no other section of Home
    // has either.
    static constexpr QLatin1StringView KeyPrefix{"addon:"};
    static constexpr QLatin1StringView TilePrefix{"mood:"};

    // Every dependency must outlive this object.
    explicit AddonHomeRows(Dependencies dependencies, QObject* parent = nullptr);
    ~AddonHomeRows() override;

    // Asks the addons whose answers are older than RefreshInterval; changed()
    // follows each new answer.
    void load() { load(audience().country); }
    // The same for the listeners of one country.
    void load(const QString& country);
    // Home is for the listeners of another country now.
    void followAudience();
    // Whether an addon has yet to answer.
    [[nodiscard]] bool isWaiting(const QString& country) const;

    // At most home::MaxOwnRows of each addon. Rows of two addons with the same
    // title carry the addon's name in it.
    [[nodiscard]] QList<AddonHomeRow> rows() const;
    // Nothing when it is gone.
    [[nodiscard]] std::optional<AddonHomeRow> row(const QString& key) const;

    // The highest addon's row of the category that holds entries of `type`.
    [[nodiscard]] std::optional<AddonRow> category(const QString& category, catalog::ResourceType type,
                                                   const QString& country) const;

    // The highest addon's tiles of one kind: &AddonMoods::moods, ::genres or
    // ::decades. Each is a shelf without entries whose id moodPage() opens.
    [[nodiscard]] QList<catalog::Shelf> tiles(QList<AddonMood> AddonMoods::*kind) const;
    [[nodiscard]] QFuture<Result<AddonMoodPage>> moodPage(const QString& tileId);

signals:
    void changed();
    // An addon answers again after it had failed.
    void recovered();

private:
    // The addon's id and the country it was asked for.
    using Key = QPair<QString, QString>;

    struct Known {
        // On the clock.
        std::uint64_t askedAt = 0;
        // An answer to an earlier request is dropped.
        std::uint64_t request = 0;
        int answersToCome = 0;
        // Whether an answer to this request was a failure, and how many
        // requests in a row had one.
        bool hasFailure = false;
        int failures = 0;
        QList<AddonRow> rows;
        AddonMoods moods;
    };

    enum class Ask { WhenOld, Now };

    [[nodiscard]] AddonAudience audience() const { return m_deps.audience ? m_deps.audience() : AddonAudience{}; }
    void ask(const QString& country, Ask when);
    void askAddon(const AddonConnection& connection, const QString& country);
    // Keeps what a request brought in `part` of its entry. A failure keeps
    // what the answer before had; an answer to an earlier request is dropped.
    template <typename T>
    void takeAnswer(const Key& key, std::uint64_t request, const Result<T>& answer, T Known::*part);
    // All answers of a request are there.
    void finishRequest(Known& known);
    // Sets the timer for the failed addon that is due first.
    void planRetry();
    void followList();
    void followMode();
    [[nodiscard]] bool inUse() const;
    [[nodiscard]] bool isOld(const Key& key) const;
    [[nodiscard]] static std::chrono::milliseconds waitAfter(const Known& known);

    Dependencies m_deps;
    QHash<Key, Known> m_known;
    std::uint64_t m_lastRequest = 0;
    std::unique_ptr<PlaybackTimer> m_retry;
};

} // namespace lmp::core::addon
