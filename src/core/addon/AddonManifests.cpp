#include "core/addon/AddonManifests.h"

#include "core/addon/AddonList.h"
#include "core/mode/ModeService.h"
#include "core/playback/PlaybackClock.h"

namespace lmp::core::addon {

AddonManifests::AddonManifests(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(dependencies)
{
    connect(&m_deps.addons, &AddonList::changed, this, &AddonManifests::refresh);
    connect(&m_deps.mode, &mode::ModeService::changed, this, &AddonManifests::refresh);
}

void AddonManifests::refresh()
{
    if (m_deps.mode.mode() != mode::SourceMode::Addons) {
        return;
    }
    for (const AddonConnection& connection : m_deps.addons.connections()) {
        if (isDue(connection)) {
            ask(connection);
        }
    }
}

void AddonManifests::doubt(const QString& addonId)
{
    m_asked.remove(addonId);
}

bool AddonManifests::isDue(const AddonConnection& connection) const
{
    const auto asked = m_asked.constFind(connection.addonId);
    if (asked == m_asked.cend() || asked->key != connection.key) {
        return true;
    }
    const auto interval = static_cast<std::uint64_t>(RefreshInterval.count());
    return m_deps.clock.nowMilliseconds() - asked->at >= interval;
}

void AddonManifests::ask(const AddonConnection& connection)
{
    m_asked.insert(connection.addonId, {connection.key, m_deps.clock.nowMilliseconds()});
    m_deps.client.manifest(connection).then(this, [this, connection](const Result<AddonManifest>& manifest) {
        // An answer for a key that was replaced meanwhile says nothing.
        if (manifest && m_asked.value(connection.addonId).key == connection.key) {
            m_deps.addons.setManifest(connection.addonId, manifest.value());
        }
    });
}

} // namespace lmp::core::addon
