#pragma once

#include "core/mode/SourceMode.h"
#include "core/model/Track.h"

#include <QString>
#include <QStringList>

// The download keys built from a song, exactly as earlier versions
// built them, so downloads they kept are found again. Pure functions, no I/O.
//
// The other song identities live beside the code that first needed them:
// catalogSourceKey (core/model/CatalogSourceKey.h) is the Tracks SourceKey;
// homeHistoryKey, the queue de-duplication key, canonicalQueueText and
// legacyCatalogSourceKey are in core/playback/LastTrackIdentity.h.
namespace lmp::core::track_keys {

// Where a song is downloaded from.
struct DownloadScope {
    ::lmp::core::mode::SourceMode mode = ::lmp::core::mode::SourceMode::LocalOnly;
    // The signed-in account in Account mode (empty while none is known).
    QString ownerId = {};
};

// The scope as keys name it: the mode name, then ":<owner id>" in Account
// mode. Empty in Account mode while no account is known.
[[nodiscard]] QString downloadScopeKey(const DownloadScope& scope);

// The key a download is kept under. A song from this PC uses its
// legacyCatalogSourceKey as is. A remote song uses "download|" + the scope
// key + a line break + that key, and has none in LocalOnly mode or while no
// account is known. Empty when the song has no key at all.
//
// Earlier versions wrote run counters into the scope ("Account:3:7"); those
// keys stay in Downloads.json as they were and are compared through
// downloadMatchKey and downloadInScope.
[[nodiscard]] QString downloadStableKey(const DownloadScope& scope, const Track& track);

// The keys a remote song's finished download can have where the library is
// this PC's: its file is here, whichever source it came from. The account
// `ownerId` names (none while no account is known), the addons, also those
// removed since, and the API key server of earlier versions.
[[nodiscard]] QStringList downloadKeysOfEverySource(const QString& ownerId, const Track& track);

// What download keys are compared by: "download|<mode>" + a line break + the
// song's key, so an earlier key and today's key of the same song match. A key
// of a song on this PC is itself.
[[nodiscard]] QString downloadMatchKey(const QString& stableKey);

// Whether a stored download key may run in the scope `scopePrefix` names
// ("download|" + downloadScopeKey + a line break): a current key by its
// prefix (so another account's is refused); an earlier one, which says
// nothing about the account, by its mode.
[[nodiscard]] bool downloadInScope(const QString& stableKey, const QString& scopePrefix);

} // namespace lmp::core::track_keys
