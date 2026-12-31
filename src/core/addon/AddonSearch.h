#pragma once

#include "core/addon/AddonClient.h"
#include "core/catalog/BroadcastSource.h"
#include "core/catalog/OnlineSearch.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <chrono>
#include <functional>
#include <optional>

namespace lmp::core::addon {

class AddonList;

// The search in Addons mode. The user's addons are asked in their order and
// the first that finds something answers alone. Melometa steps in when none
// of them does, and when they are slow: what it finds by then stays, so that
// results never change under the listener's hand.
//
// GUI thread only.
class AddonSearch final : public QObject, public catalog::OnlineSearch {
    Q_OBJECT

public:
    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        // Melometa, used while `fallbackOn` says so.
        catalog::OnlineSearch& fallback;
        std::function<bool()> fallbackOn;
        // Finds the live radio stations; without it none are looked for.
        catalog::BroadcastSource* broadcasts = nullptr;
        // Whose listeners to answer for (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    static constexpr std::chrono::milliseconds SlowAfter{std::chrono::seconds(3)};

    // Everything in `dependencies` outlives this object.
    explicit AddonSearch(Dependencies dependencies, std::chrono::milliseconds slowAfter = SlowAfter,
                         QObject* parent = nullptr);

    void start(const QString& query, OnResults onResults) override;
    void cancel() override;
    void retryAlbums() override;

private:
    void askAddons();
    void askForStations();
    void takeFindings(const Result<AddonFindings>& answer);
    void startFallback();
    void takeFallback(const catalog::OnlineResults& results);
    // In place of all but the stations.
    void takeResults(catalog::OnlineResults results);
    void report();

    Dependencies m_deps;
    QTimer m_slow;
    QString m_query;
    OnResults m_onResults;
    catalog::OnlineResults m_results;
    // Counts searches; an answer for an older one is dropped.
    quint64 m_search = 0;
    bool m_addonsAsked = false;
    // Whose results are shown, once somebody found something.
    enum class Source { None, Addon, Fallback };
    Source m_shown = Source::None;
    // What the fallback said so far, once it was asked.
    std::optional<catalog::OnlineResults> m_fallback;
};

} // namespace lmp::core::addon
