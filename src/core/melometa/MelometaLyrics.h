#pragma once

#include "core/async/Result.h"
#include "core/lyrics/LyricsService.h"
#include "core/melometa/MelometaClient.h"

#include <QFuture>
#include <QObject>

#include <optional>

namespace lmp::core::melometa {

// Finds a song's lyrics in the free lyrics service. The exact song is asked
// for first; when it is not there, or only without times, a search looks
// through its other versions. Times are given only when they belong to a
// recording of the wanted length: a version with a longer intro would light
// up every line at the wrong moment, so its words come without them.
//
// GUI thread only, where futures finish. `client` outlives this.
class MelometaLyrics final : public QObject {
    Q_OBJECT

public:
    using Outcome = Result<lyrics::LyricsResult>;

    explicit MelometaLyrics(MelometaClient& client, QObject* parent = nullptr);

    // Not found, without asking, for a song with no title or artist.
    [[nodiscard]] QFuture<Outcome> find(const lyrics::LyricsQuery& query);

private:
    // `exact` is the exact song's lyrics when they have no times.
    [[nodiscard]] QFuture<Outcome> search(const lyrics::LyricsQuery& query,
                                          const std::optional<lyrics::LyricsResult>& exact);

    MelometaClient& m_client;
};

} // namespace lmp::core::melometa
