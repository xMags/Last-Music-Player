#include "core/addon/AddonStatusCheck.h"

#include "core/addon/AddonList.h"

#include <QList>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace lmp::core::addon {

namespace {

[[nodiscard]] bool holds(const QList<AddonConnection>& connections, const QString& addonId)
{
    return std::any_of(connections.cbegin(), connections.cend(),
                       [&addonId](const AddonConnection& connection) { return connection.addonId == addonId; });
}

} // namespace

AddonStatusCheck::AddonStatusCheck(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    connect(&m_deps.addons, &AddonList::changed, this, &AddonStatusCheck::update);
}

void AddonStatusCheck::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    m_active = active;
    if (!m_active) {
        // Forgotten, so they are asked again the next time.
        m_entries.removeIf([](const auto& entry) { return entry.value().question != 0; });
        emit changed();
        return;
    }
    update();
}

AddonStatus AddonStatusCheck::status(const QString& addonId) const
{
    return m_entries.value(addonId).status;
}

void AddonStatusCheck::askAgain(const QString& addonId)
{
    if (!m_active) {
        return;
    }
    for (const AddonConnection& connection : m_deps.addons.connections()) {
        if (connection.addonId == addonId && m_entries.value(addonId).question == 0) {
            ask(connection);
        }
    }
}

void AddonStatusCheck::update()
{
    forgetNoLongerAsked();
    if (m_active) {
        askWhereDue();
    }
}

void AddonStatusCheck::forgetNoLongerAsked()
{
    const QList<PlaybackAddon>& addons = m_deps.addons.addons();
    m_entries.removeIf([&addons](const auto& entry) {
        const auto addon = std::find_if(addons.cbegin(), addons.cend(), [&entry](const PlaybackAddon& known) {
            return known.id == entry.key();
        });
        return addon == addons.cend() || (!addon->enabled && entry.value().question != 0);
    });
}

void AddonStatusCheck::askWhereDue()
{
    const QList<AddonConnection> connections = m_deps.addons.connections();
    for (const AddonConnection& connection : connections) {
        if (isDue(connection)) {
            ask(connection);
        }
    }
    // The list leaves out those without a key it can read.
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        if (addon.enabled && !holds(connections, addon.id)) {
            finish(addon.id, AddonStatus::WrongKey);
        }
    }
}

bool AddonStatusCheck::isDue(const AddonConnection& connection) const
{
    const auto entry = m_entries.constFind(connection.addonId);
    if (entry == m_entries.cend() || entry->key != connection.key) {
        return true;
    }
    return entry->question == 0 && m_deps.now() - entry->askedAt >= MinimumInterval;
}

void AddonStatusCheck::ask(const AddonConnection& connection)
{
    const QString id = connection.addonId;
    const quint64 question = ++m_lastQuestion;
    if (m_entries.value(id).key != connection.key) {
        // What it said about another key means nothing now.
        show(id, AddonStatus::Unknown);
    }
    Entry& entry = m_entries[id];
    entry.key = connection.key;
    entry.askedAt = m_deps.now();
    entry.question = question;

    QTimer::singleShot(CheckingDelay, this, [this, id, question]() {
        if (isUnderWay(id, question)) {
            show(id, AddonStatus::Checking);
        }
    });
    m_deps.client.manifest(connection)
        .then(this, [this, connection, question](const Result<AddonManifest>& manifest) {
            if (!isUnderWay(connection.addonId, question)) {
                return;
            }
            if (!manifest || !manifest.value().worksHere()) {
                const bool refused = !manifest && manifest.failure().kind == FailureKind::Unauthorized;
                finish(connection.addonId, refused ? AddonStatus::WrongKey : AddonStatus::Unreachable);
                return;
            }
            const AddonAbilities abilities = manifest.value().abilities;
            if (connection.key.isEmpty() || !abilities.testFlag(AddonAbility::Match)) {
                // Its manifest is all there is to test a key with.
                finish(connection.addonId, AddonStatus::Ready);
            } else {
                checkKey(connection, abilities, question);
            }
            m_deps.addons.setManifest(connection.addonId, manifest.value());
        });
}

void AddonStatusCheck::checkKey(const AddonConnection& connection, AddonAbilities abilities, quint64 question)
{
    m_deps.client.checkKey(connection, abilities)
        .then(this, [this, id = connection.addonId, question](const Result<void>& checked) {
            if (!isUnderWay(id, question)) {
                return;
            }
            if (checked) {
                finish(id, AddonStatus::Ready);
                return;
            }
            const bool refused = checked.failure().kind == FailureKind::Unauthorized;
            finish(id, refused ? AddonStatus::WrongKey : AddonStatus::Unreachable);
        });
}

void AddonStatusCheck::finish(const QString& addonId, AddonStatus status)
{
    m_entries[addonId].question = 0;
    show(addonId, status);
}

void AddonStatusCheck::show(const QString& addonId, AddonStatus status)
{
    Entry& entry = m_entries[addonId];
    if (entry.status == status) {
        return;
    }
    entry.status = status;
    emit changed();
}

bool AddonStatusCheck::isUnderWay(const QString& addonId, quint64 question) const
{
    return m_entries.value(addonId).question == question;
}

} // namespace lmp::core::addon
