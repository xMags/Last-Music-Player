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
constexpr QLatin1StringView kOffersHome{"offersHome"};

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

} // namespace

AddonList::AddonList(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(dependencies)
{
    load();
}

bool AddonList::canPlay() const
{
    return std::any_of(m_addons.cbegin(), m_addons.cend(), [](const PlaybackAddon& addon) { return addon.enabled; });
}

QList<AddonConnection> AddonList::connections() const
{
    QList<AddonConnection> connections;
    for (const PlaybackAddon& addon : m_addons) {
        if (!addon.enabled) {
            continue;
        }
        const Result<std::optional<QString>> key = m_deps.secrets.readAddonKey(addon.id);
        if (key && key.value()) {
            connections.append({addon.id, addon.baseUrl, *key.value()});
        }
    }
    return connections;
}

QFuture<AddOutcome> AddonList::add(const QString& address, const QString& key)
{
    const std::optional<QString> baseUrl = addonAddress(address);
    if (!baseUrl) {
        return ready(AddOutcome::InvalidAddress);
    }
    const QString cleanKey = key.trimmed();
    if (cleanKey.isEmpty()) {
        return ready(AddOutcome::MissingKey);
    }
    if (hasControlCharacters(cleanKey)) {
        return ready(AddOutcome::WrongKey);
    }
    const AddonConnection connection{{}, *baseUrl, cleanKey};
    return m_deps.client.manifest(*baseUrl)
        .then(this,
              [this, connection](const Result<AddonManifest>& manifest) {
                  if (manifest) {
                      return checkKey(manifest.value(), connection);
                  }
                  // Something answered, only not as an addon does.
                  const Failure& failure = manifest.failure();
                  const bool answered = failure.kind != FailureKind::Server
                      && (failure.httpStatus != 0 || failure.kind == FailureKind::InvalidResponse);
                  return ready(answered ? AddOutcome::NotAnAddon : AddOutcome::Unreachable);
              })
        .unwrap();
}

QFuture<AddOutcome> AddonList::checkKey(const AddonManifest& manifest, const AddonConnection& connection)
{
    if (manifest.contract != ContractVersion || !manifest.playsSongs) {
        return ready(AddOutcome::Unsupported);
    }
    return m_deps.client.checkKey(connection).then(this, [this, manifest, connection](const Result<void>& checked) {
        if (checked) {
            return keep(manifest, connection);
        }
        const FailureKind kind = checked.failure().kind;
        const bool refused = kind == FailureKind::Unauthorized || kind == FailureKind::Forbidden;
        return refused ? AddOutcome::WrongKey : AddOutcome::Unreachable;
    });
}

AddOutcome AddonList::keep(const AddonManifest& manifest, const AddonConnection& connection)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease) {
        return AddOutcome::Busy;
    }
    const QString name = manifest.name.isEmpty() ? QUrl(connection.baseUrl).host() : manifest.name;
    QList<PlaybackAddon> addons = m_addons;
    auto addon = std::find_if(addons.begin(), addons.end(), [&connection](const PlaybackAddon& known) {
        return known.baseUrl == connection.baseUrl;
    });
    if (addon == addons.end()) {
        addons.append({QUuid::createUuid().toString(QUuid::WithoutBraces), name, connection.baseUrl});
        addon = std::prev(addons.end());
    }
    addon->name = name;
    addon->enabled = true;
    addon->offersHome = manifest.offersHome;

    if (!m_deps.secrets.writeAddonKey(addon->id, connection.key)) {
        return AddOutcome::StorageFailed;
    }
    return save(addons) ? AddOutcome::Added : AddOutcome::StorageFailed;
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
    const qsizetype index = indexOf(id);
    if (index < 0 || m_addons.at(index).enabled == enabled) {
        return;
    }
    QList<PlaybackAddon> addons = m_addons;
    addons[index].enabled = enabled;
    [[maybe_unused]] const bool saved = save(addons);
}

void AddonList::setOffersHome(const QString& id, bool offersHome)
{
    const qsizetype index = indexOf(id);
    if (index < 0 || m_addons.at(index).offersHome == offersHome) {
        return;
    }
    QList<PlaybackAddon> addons = m_addons;
    addons[index].offersHome = offersHome;
    [[maybe_unused]] const bool saved = save(addons);
}

void AddonList::moveUp(const QString& id)
{
    const qsizetype index = indexOf(id);
    if (index < 1) {
        return;
    }
    QList<PlaybackAddon> addons = m_addons;
    addons.swapItemsAt(index, index - 1);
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
                         object.value(kOffersHome).toBool()});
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
                                  {kOffersHome, addon.offersHome}});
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
