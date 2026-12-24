#include "core/addon/AddonHomeRows.h"

#include "core/mode/ModeService.h"
#include "core/playback/PlaybackClock.h"

#include <QSet>
#include <QUrl>

#include <algorithm>

namespace lmp::core::addon {

namespace {

// Tells rows of the same title apart: by the addon's name, or by its address
// when the name is the same too.
void nameTwins(QList<AddonHomeRow>& rows, const QHash<QString, QString>& addressOfRow)
{
    const QList<AddonHomeRow> given = rows;
    for (AddonHomeRow& row : rows) {
        const QString& address = addressOfRow[row.key];
        const auto isTwin = [&](const AddonHomeRow& other) {
            return addressOfRow[other.key] != address && other.title.compare(row.title, Qt::CaseInsensitive) == 0;
        };
        if (std::none_of(given.cbegin(), given.cend(), isTwin)) {
            continue;
        }
        const bool sameName = std::any_of(given.cbegin(), given.cend(), [&](const AddonHomeRow& other) {
            return isTwin(other) && other.addonName == row.addonName;
        });
        row.title += QStringLiteral(" · ") + (sameName ? QUrl(address).authority() : row.addonName);
    }
}

} // namespace

AddonHomeRows::AddonHomeRows(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(dependencies)
{
    connect(&m_deps.addons, &AddonList::changed, this, &AddonHomeRows::followList);
    connect(&m_deps.mode, &mode::ModeService::changed, this, &AddonHomeRows::followMode);
}

void AddonHomeRows::load()
{
    ask(Ask::WhenOld);
}

QList<AddonHomeRow> AddonHomeRows::rows() const
{
    QList<AddonHomeRow> rows;
    QHash<QString, QString> addressOfRow;
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        for (const AddonRow& row : m_known.value(addon.id).rows) {
            const QString key = KeyPrefix + addon.id + QLatin1Char(':') + row.id;
            rows.append({key, row.title, addon.name, row.songs});
            addressOfRow.insert(key, addon.baseUrl);
        }
    }
    nameTwins(rows, addressOfRow);
    return rows;
}

std::optional<AddonHomeRow> AddonHomeRows::row(const QString& key) const
{
    const QList<AddonHomeRow> all = rows();
    const auto found =
        std::find_if(all.cbegin(), all.cend(), [&key](const AddonHomeRow& row) { return row.key == key; });
    return found == all.cend() ? std::nullopt : std::optional(*found);
}

void AddonHomeRows::ask(Ask when)
{
    if (!inUse()) {
        return;
    }
    QSet<QString> due;
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        if (!addon.enabled) {
            continue;
        }
        if (!addon.offersHome) {
            askWhetherItHasRows(addon);
        } else if (when == Ask::Now || isOld(m_known.value(addon.id).rowsAskedAt)) {
            due.insert(addon.id);
        }
    }
    if (due.isEmpty()) {
        return;
    }
    for (const AddonConnection& connection : m_deps.addons.connections()) {
        if (due.contains(connection.addonId)) {
            askForRows(connection);
        }
    }
}

void AddonHomeRows::askForRows(const AddonConnection& connection)
{
    const std::uint64_t request = ++m_lastRequest;
    Known& known = m_known[connection.addonId];
    known.rowsAskedAt = m_deps.clock.nowMilliseconds();
    known.request = request;
    m_deps.client.homeRows(connection).then(
        this, [this, addonId = connection.addonId, request](const Result<QList<AddonRow>>& rows) {
            takeRows(addonId, request, rows);
        });
}

void AddonHomeRows::takeRows(const QString& addonId, std::uint64_t request, const Result<QList<AddonRow>>& rows)
{
    const auto known = m_known.find(addonId);
    if (known == m_known.end() || known->request != request) {
        return;
    }
    known->rows = rows.valueOr({});
    emit changed();
}

void AddonHomeRows::askWhetherItHasRows(const PlaybackAddon& addon)
{
    Known& known = m_known[addon.id];
    if (known.manifestRead || !isOld(known.manifestAskedAt)) {
        return;
    }
    known.manifestAskedAt = m_deps.clock.nowMilliseconds();
    m_deps.client.manifest(addon.baseUrl).then(this, [this, id = addon.id](const Result<AddonManifest>& manifest) {
        const auto asked = m_known.find(id);
        if (asked == m_known.end() || !manifest) {
            return;
        }
        asked->manifestRead = true;
        // The list then changes, and its rows are asked for.
        m_deps.addons.setOffersHome(id, manifest.value().offersHome);
    });
}

void AddonHomeRows::followList()
{
    QSet<QString> switchedOn;
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        if (addon.enabled) {
            switchedOn.insert(addon.id);
        }
    }
    m_known.removeIf([&switchedOn](const QHash<QString, Known>::iterator& entry) { return !switchedOn.contains(entry.key()); });
    // Also after a mere change of order.
    emit changed();
    ask(Ask::Now);
}

void AddonHomeRows::followMode()
{
    if (inUse() || m_known.isEmpty()) {
        return;
    }
    m_known.clear();
    emit changed();
}

bool AddonHomeRows::inUse() const
{
    return m_deps.mode.mode() == mode::SourceMode::Addons;
}

bool AddonHomeRows::isOld(std::uint64_t askedAt) const
{
    const auto interval = static_cast<std::uint64_t>(RefreshInterval.count());
    return askedAt == 0 || m_deps.clock.nowMilliseconds() - askedAt >= interval;
}

} // namespace lmp::core::addon
