#include "core/addon/AddonList.h"

#include "core/account/SecretStore.h"
#include "core/library/UserDataOperationGate.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <optional>

namespace lmp::core::addon {

namespace keys = settings::keys;

namespace {

constexpr QLatin1StringView kId{"id"};
constexpr QLatin1StringView kName{"name"};
constexpr QLatin1StringView kAddress{"address"};
constexpr QLatin1StringView kEnabled{"enabled"};
constexpr QLatin1StringView kAbilities{"abilities"};
constexpr QLatin1StringView kLogo{"logo"};
constexpr QLatin1StringView kNeedsKey{"needsKey"};

[[nodiscard]] QFuture<AddOutcome> ready(AddOutcome outcome)
{
    return QtFuture::makeReadyValueFuture(outcome);
}

// Header values must not carry control characters, which could end the
// header early.
[[nodiscard]] bool hasControlCharacters(const QString& text)
{
    return std::any_of(text.cbegin(), text.cend(), [](QChar character) {
        return character.unicode() < 0x20 || character.unicode() == 0x7f;
    });
}

[[nodiscard]] std::optional<AddOutcome> problemWithKey(const QString& key)
{
    if (key.isEmpty()) {
        return AddOutcome::MissingKey;
    }
    return hasControlCharacters(key) ? std::optional(AddOutcome::WrongKey) : std::nullopt;
}

// Entries from before kNeedsKey was kept are of addons that play any song,
// which went without saying.
[[nodiscard]] AddonAbilities storedAbilities(const QJsonObject& entry)
{
    QJsonArray names = entry.value(kAbilities).toArray();
    if (!entry.contains(kNeedsKey)) {
        for (const QJsonValue& name : abilityNames(PlaysAnySong | AddonAbility::Prepare)) {
            names.append(name);
        }
    }
    return abilitiesFrom(names);
}

[[nodiscard]] AddonLookup lookupFrom(const Result<AddonManifest>& manifest, const QString& baseUrl)
{
    if (!manifest) {
        // Something answered, only not as an addon does.
        const Failure& failure = manifest.failure();
        const bool answered = failure.kind != FailureKind::Server
            && (failure.httpStatus != 0 || failure.kind == FailureKind::InvalidResponse);
        return {{}, answered ? AddOutcome::NotAnAddon : AddOutcome::Unreachable};
    }
    const AddonManifest& found = manifest.value();
    if (!found.worksHere()) {
        return {{}, AddOutcome::Unsupported};
    }
    const QString name = found.name.isEmpty() ? QUrl(baseUrl).host() : found.name;
    return {{name, baseUrl, found.abilities, found.logoUrl, found.needsKey}, std::nullopt};
}

} // namespace

AddonList::AddonList(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(dependencies)
{
    load();
}

QList<AddonConnection> AddonList::connections() const
{
    return connections(AddonAbilities());
}

QList<AddonConnection> AddonList::connections(AddonAbilities needed) const
{
    QList<AddonConnection> connections;
    for (const PlaybackAddon& addon : m_addons) {
        if ((addon.abilities & needed) != needed) {
            continue;
        }
        if (const std::optional<AddonConnection> connection = connectionTo(addon)) {
            connections.append(*connection);
        }
    }
    return connections;
}

std::optional<AddonConnection> AddonList::connectionTo(const PlaybackAddon& addon) const
{
    if (!addon.enabled) {
        return std::nullopt;
    }
    if (!addon.needsKey) {
        return AddonConnection{addon.id, addon.baseUrl, {}};
    }
    const Result<std::optional<QString>> key = m_deps.secrets.readAddonKey(addon.id);
    if (!key || !key.value()) {
        return std::nullopt;
    }
    return AddonConnection{addon.id, addon.baseUrl, *key.value()};
}

AddonAbilities AddonList::abilitiesOf(const QString& id) const
{
    const qsizetype index = indexOf(id);
    return index < 0 ? AddonAbilities() : m_addons.at(index).abilities;
}

AddonAbilities AddonList::abilities() const
{
    AddonAbilities abilities;
    for (const PlaybackAddon& addon : m_addons) {
        if (addon.enabled) {
            abilities |= addon.abilities;
        }
    }
    return abilities;
}

QFuture<AddonLookup> AddonList::lookUp(const QString& address)
{
    const RequestScope::Token request = m_requests.next();
    const std::optional<QString> baseUrl = addonAddress(address);
    if (!baseUrl) {
        return QtFuture::makeReadyValueFuture(AddonLookup{{}, AddOutcome::InvalidAddress});
    }
    return m_deps.client.manifest(*baseUrl).then(
        this, [this, request, baseUrl = *baseUrl](const Result<AddonManifest>& manifest) {
            if (!m_requests.isCurrent(request)) {
                return AddonLookup{{}, AddOutcome::Cancelled};
            }
            return lookupFrom(manifest, baseUrl);
        });
}

QFuture<AddOutcome> AddonList::add(const FoundAddon& addon, const QString& key)
{
    if (!addon.needsKey) {
        return ready(keep(addon, {}));
    }
    const QString cleanKey = key.trimmed();
    if (const std::optional<AddOutcome> problem = problemWithKey(cleanKey)) {
        return ready(*problem);
    }
    return askAboutKey({{}, addon.baseUrl, cleanKey}, addon.abilities,
                       [this, addon, cleanKey]() { return keep(addon, cleanKey); });
}

QFuture<AddOutcome> AddonList::add(const QString& address, const QString& key)
{
    const std::optional<AddOutcome> problem = problemWithKey(key.trimmed());
    if (problem && addonAddress(address)) {
        return ready(*problem);
    }
    return lookUp(address)
        .then(this,
              [this, key](const AddonLookup& found) {
                  return found.problem ? ready(*found.problem) : add(found.addon, key);
              })
        .unwrap();
}

QFuture<AddOutcome> AddonList::changeKey(const QString& id, const QString& key, KeyCheck check)
{
    const QString cleanKey = key.trimmed();
    if (const std::optional<AddOutcome> problem = problemWithKey(cleanKey)) {
        return ready(*problem);
    }
    const qsizetype index = indexOf(id);
    if (index < 0) {
        return ready(AddOutcome::StorageFailed);
    }
    if (check == KeyCheck::Skip) {
        return ready(storeKey(id, cleanKey));
    }
    const PlaybackAddon& addon = m_addons.at(index);
    return askAboutKey({id, addon.baseUrl, cleanKey}, addon.abilities,
                       [this, id, cleanKey]() { return storeKey(id, cleanKey); });
}

void AddonList::cancelAdding()
{
    m_requests.invalidate();
}

QFuture<AddOutcome> AddonList::askAboutKey(const AddonConnection& connection, AddonAbilities abilities,
                                           const std::function<AddOutcome()>& store)
{
    const RequestScope::Token request = m_requests.next();
    return m_deps.client.checkKey(connection, abilities)
        .then(this, [this, request, store](const Result<void>& checked) {
            if (!m_requests.isCurrent(request)) {
                return AddOutcome::Cancelled;
            }
            if (checked) {
                return store();
            }
            return checked.failure().kind == FailureKind::Unauthorized ? AddOutcome::WrongKey
                                                                       : AddOutcome::Unreachable;
        });
}

AddOutcome AddonList::keep(const FoundAddon& found, const QString& key)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease) {
        return AddOutcome::Busy;
    }
    QList<PlaybackAddon> addons = m_addons;
    auto addon = std::find_if(addons.begin(), addons.end(),
                              [&found](const PlaybackAddon& known) { return known.baseUrl == found.baseUrl; });
    if (addon == addons.end()) {
        addons.append({QUuid::createUuid().toString(QUuid::WithoutBraces), {}, found.baseUrl});
        addon = std::prev(addons.end());
    }
    addon->name = found.name;
    addon->enabled = true;
    addon->abilities = found.abilities;
    addon->logoUrl = found.logoUrl;
    addon->needsKey = found.needsKey;

    const Result<void> stored = found.needsKey ? m_deps.secrets.writeAddonKey(addon->id, key)
                                               : m_deps.secrets.removeAddonKey(addon->id);
    if (!stored) {
        return AddOutcome::StorageFailed;
    }
    return save(addons) ? AddOutcome::Added : AddOutcome::StorageFailed;
}

AddOutcome AddonList::storeKey(const QString& id, const QString& key)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease) {
        return AddOutcome::Busy;
    }
    // Removed while the addon was asked: its key must not come back.
    if (indexOf(id) < 0 || !m_deps.secrets.writeAddonKey(id, key)) {
        return AddOutcome::StorageFailed;
    }
    emit changed();
    return AddOutcome::Added;
}

bool AddonList::remove(const QString& id)
{
    const qsizetype index = indexOf(id);
    if (index < 0 || !m_deps.secrets.removeAddonKey(id)) {
        return false;
    }
    QList<PlaybackAddon> addons = m_addons;
    addons.removeAt(index);
    return save(addons);
}

bool AddonList::removeAll()
{
    const QList<PlaybackAddon> addons = m_addons;
    return std::count_if(addons.cbegin(), addons.cend(), [this](const PlaybackAddon& addon) {
               return !remove(addon.id);
           }) == 0;
}

void AddonList::setEnabled(const QString& id, bool enabled)
{
    edit(id, [enabled](PlaybackAddon& addon) { addon.enabled = enabled; });
}

void AddonList::setManifest(const QString& id, const AddonManifest& manifest)
{
    edit(id, [&manifest](PlaybackAddon& addon) {
        addon.abilities = manifest.abilities;
        addon.logoUrl = manifest.logoUrl;
        addon.needsKey = manifest.needsKey;
    });
}

void AddonList::moveUp(const QString& id)
{
    move(id, -1);
}

void AddonList::moveDown(const QString& id)
{
    move(id, 1);
}

void AddonList::edit(const QString& id, const std::function<void(PlaybackAddon&)>& change)
{
    const qsizetype index = indexOf(id);
    if (index < 0) {
        return;
    }
    QList<PlaybackAddon> addons = m_addons;
    change(addons[index]);
    if (addons != m_addons) {
        [[maybe_unused]] const bool saved = save(addons);
    }
}

void AddonList::move(const QString& id, qsizetype distance)
{
    const qsizetype from = indexOf(id);
    const qsizetype to = from + distance;
    if (from < 0 || to < 0 || to >= m_addons.size()) {
        return;
    }
    QList<PlaybackAddon> addons = m_addons;
    addons.swapItemsAt(from, to);
    [[maybe_unused]] const bool saved = save(addons);
}

qsizetype AddonList::indexOf(const QString& id) const
{
    const auto found = std::find_if(m_addons.cbegin(), m_addons.cend(),
                                    [&id](const PlaybackAddon& addon) { return addon.id == id; });
    return found == m_addons.cend() ? -1 : std::distance(m_addons.cbegin(), found);
}

void AddonList::load()
{
    const QByteArray stored = m_deps.settings.string(keys::PlaybackAddons).toUtf8();
    for (const QJsonValue& entry : QJsonDocument::fromJson(stored).array()) {
        const QJsonObject object = entry.toObject();
        const std::optional<QString> address = addonAddress(object.value(kAddress).toString());
        const QString id = object.value(kId).toString();
        if (!address || id.isEmpty()) {
            continue;
        }
        m_addons.append({id, object.value(kName).toString(), *address, object.value(kEnabled).toBool(true),
                         storedAbilities(object), object.value(kLogo).toString(),
                         object.value(kNeedsKey).toBool(true)});
    }
}

bool AddonList::save(const QList<PlaybackAddon>& addons)
{
    QJsonArray stored;
    for (const PlaybackAddon& addon : addons) {
        stored.append(QJsonObject{{kId, addon.id},
                                  {kName, addon.name},
                                  {kAddress, addon.baseUrl},
                                  {kEnabled, addon.enabled},
                                  {kAbilities, abilityNames(addon.abilities)},
                                  {kLogo, addon.logoUrl},
                                  {kNeedsKey, addon.needsKey}});
    }
    const QByteArray text = QJsonDocument(stored).toJson(QJsonDocument::Compact);
    if (!m_deps.settings.trySetString(keys::PlaybackAddons, QString::fromUtf8(text))) {
        return false;
    }
    m_addons = addons;
    emit changed();
    return true;
}

} // namespace lmp::core::addon
