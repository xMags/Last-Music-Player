#pragma once

#include <QString>

namespace lmp::core {

class SettingsStore;
namespace account {
class SecretStore;
}

// Removes what earlier versions kept to reach a music server with an API key,
// which this version no longer does: the key (in the credential store, and in
// the settings file of the oldest versions), the server's address and the
// songs fetched ahead from it. Songs, likes and downloads that came from the
// server stay.
//
// Run at every start: what could not be removed is tried again next time.
void removeRetiredApiKey(account::SecretStore& secrets, SettingsStore& settings, const QString& streamCacheFolder);

} // namespace lmp::core
