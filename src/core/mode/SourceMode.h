#pragma once

#include <QLatin1StringView>
#include <QString>

namespace lmp::core::mode {

// Where remote music comes from. Stored in Settings.json under the key
// RemoteAccessMode with exactly the names below; installed versions read the
// same value, so the names must never change.
enum class SourceMode {
    // Only files on this PC.
    LocalOnly,
    // The user's own provider, reached with a base address and an API key.
    ApiKey,
    // The signed-in account service.
    Account,
    // No source of the user's own: addons find the music, beside the files
    // on this PC.
    Addons,
};

inline constexpr QLatin1StringView LocalOnlyModeName{"LocalOnly"};
inline constexpr QLatin1StringView ApiKeyModeName{"ApiKey"};
inline constexpr QLatin1StringView AccountModeName{"Account"};
inline constexpr QLatin1StringView AddonsModeName{"Addons"};

// The stored name of a mode.
[[nodiscard]] constexpr QLatin1StringView sourceModeName(SourceMode mode) noexcept
{
    switch (mode) {
    case SourceMode::ApiKey:
        return ApiKeyModeName;
    case SourceMode::Account:
        return AccountModeName;
    case SourceMode::Addons:
        return AddonsModeName;
    case SourceMode::LocalOnly:
        break;
    }
    return LocalOnlyModeName;
}

// Whether the library is this PC's own: its files, playlists and likes, with
// the downloads of the other sources listed among them.
[[nodiscard]] constexpr bool keepsLibraryOnThisPc(SourceMode mode) noexcept
{
    return mode == SourceMode::LocalOnly || mode == SourceMode::Addons;
}

// The name the library database knows a mode's data by. Addons shares
// LocalOnly's: earlier versions accept only the three first names.
[[nodiscard]] constexpr QLatin1StringView databaseContextName(SourceMode mode) noexcept
{
    return keepsLibraryOnThisPc(mode) ? LocalOnlyModeName : sourceModeName(mode);
}

// Reads a stored, non-empty value: exactly "Account", "ApiKey" and "Addons"
// (case and spaces count) name those modes; every other text, "LocalOnly"
// included, means LocalOnly. Versions without addons read their name as
// LocalOnly too. An empty or missing value is not read here: it is
// a first run (ModeService).
[[nodiscard]] inline SourceMode sourceModeFromStored(const QString& stored)
{
    if (stored == AccountModeName) {
        return SourceMode::Account;
    }
    if (stored == ApiKeyModeName) {
        return SourceMode::ApiKey;
    }
    if (stored == AddonsModeName) {
        return SourceMode::Addons;
    }
    return SourceMode::LocalOnly;
}

} // namespace lmp::core::mode
