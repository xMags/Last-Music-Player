#include "core/playback/QueueTrackIdentity.h"

#include <QLatin1StringView>

namespace lmp::core {

QString queueTrackIdentity(const Track& track)
{
    if (track.isRemote()) {
        const QString& id = track.remoteId.isEmpty() ? track.sourceUrl : track.remoteId;
        return id.isEmpty() ? QString() : QLatin1StringView("remote|") + id;
    }
    return track.filePath.isEmpty() ? QString() : QLatin1StringView("local|") + track.filePath;
}

} // namespace lmp::core
