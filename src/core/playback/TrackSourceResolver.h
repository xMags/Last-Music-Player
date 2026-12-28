#pragma once

#include "core/async/Result.h"
#include "core/model/Track.h"
#include "platform/AudioFormat.h"
#include "platform/BroadcastReach.h"

#include <QFuture>
#include <QUrl>

#include <optional>
#include <utility>

namespace lmp::core {

// What the audio player opens for a song, and the audio it holds when the
// service that handed it out said so.
struct TrackSource {
    // Implicit on purpose: most sources are only an address.
    TrackSource(QUrl address, std::optional<platform::AudioFormat> declaredFormat = std::nullopt) // NOLINT(google-explicit-constructor)
        : url(std::move(address))
        , format(std::move(declaredFormat))
    {
    }

    QUrl url;
    std::optional<platform::AudioFormat> format;
    // For a live station.
    platform::BroadcastReach reach = platform::BroadcastReach::Anywhere;
};

// Finds the address the audio player opens for a song: a local file, or a
// remote address a service hands out. The player controller asks once per
// load and drops an answer that arrives after a newer load started, so an
// implementation never has to cancel anything itself.
//
// Called on the controller's thread. The future may finish on any thread;
// the controller takes the result on its own thread.
class TrackSourceResolver {
public:
    virtual ~TrackSourceResolver() = default;

    [[nodiscard]] virtual QFuture<Result<TrackSource>> resolve(const Track& track) = 0;

    // Like resolve, but never reuses an address the song already carries:
    // used when that address stopped working mid-song. The same as resolve
    // for sources that hand out no addresses of their own.
    [[nodiscard]] virtual QFuture<Result<TrackSource>> refresh(const Track& track) { return resolve(track); }

protected:
    TrackSourceResolver() = default;
    TrackSourceResolver(const TrackSourceResolver&) = default;
    TrackSourceResolver& operator=(const TrackSourceResolver&) = default;
};

// Songs on this machine: the file path as a file address. Fails with
// FailureKind::NotFound when the song has no path or the file is gone. The
// answer is ready at once (the check is a single file lookup).
class LocalFileSourceResolver final : public TrackSourceResolver {
public:
    [[nodiscard]] QFuture<Result<TrackSource>> resolve(const Track& track) override;
};

} // namespace lmp::core
