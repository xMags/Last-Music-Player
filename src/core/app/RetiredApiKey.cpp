#include "core/app/RetiredApiKey.h"

#include "core/account/SecretStore.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QDir>
#include <QLoggingCategory>

namespace lmp::core {

namespace {

Q_LOGGING_CATEGORY(lcRetiredApiKey, "lmp.retired-api-key")

} // namespace

void removeRetiredApiKey(account::SecretStore& secrets, SettingsStore& settings, const QString& streamCacheFolder)
{
    const bool keyRemoved = secrets.removeRetiredApiKey().isOk();
    const bool plainKeyRemoved = settings.remove(settings::keys::ProviderApiKey);
    const bool addressRemoved = settings.remove(settings::keys::ProviderBaseUrl);
    QDir songs(streamCacheFolder);
    const bool songsRemoved = !songs.exists() || songs.removeRecursively();
    if (!keyRemoved || !plainKeyRemoved || !addressRemoved || !songsRemoved) {
        qCWarning(lcRetiredApiKey) << "some of the old API key connection could not be removed";
    }
}

} // namespace lmp::core
