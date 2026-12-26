#pragma once

#include "core/addon/AddonClient.h"
#include "core/async/Result.h"
#include "core/lyrics/LyricsService.h"

#include <QFuture>
#include <QObject>

#include <functional>

namespace lmp::core::addon {

class AddonList;

// Lyrics while addons play: the built-in source's first, which often have
// times, then the plain words an addon has.
//
// GUI thread only, where futures finish.
class AddonLyricsFinder final : public QObject {
    Q_OBJECT

public:
    using Outcome = Result<lyrics::LyricsResult>;

    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        // The built-in source, asked while `builtInOn`.
        std::function<QFuture<Outcome>(const lyrics::LyricsQuery&)> builtIn;
        std::function<bool()> builtInOn;
    };

    // Everything in `dependencies` outlives this object.
    explicit AddonLyricsFinder(Dependencies dependencies, QObject* parent = nullptr);

    [[nodiscard]] QFuture<Outcome> find(const lyrics::LyricsQuery& query);

private:
    [[nodiscard]] QFuture<Outcome> askAddons(const lyrics::LyricsQuery& query);

    Dependencies m_deps;
};

} // namespace lmp::core::addon
