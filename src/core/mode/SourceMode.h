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
    // Free public music databases, asked straight from this PC: browsing
    // without an account, beside the files on this PC.
    Melometa,
};

inline constexpr QLatin1StringView LocalOnlyModeName{"LocalOnly"};
inline constexpr QLatin1StringView ApiKeyModeName{"ApiKey"};
inline constexpr QLatin1StringView AccountModeName{"Account"};
inline constexpr QLatin1StringView MelometaModeName{"Melometa"};

// The stored name of a mode.
[[nodiscard]] constexpr QLatin1StringView sourceModeName(SourceMode mode) noexcept
{
    switch (mode) {
    case SourceMode::ApiKey:
        return ApiKeyModeName;
    case SourceMode::Account:
        return AccountModeName;
    case SourceMode::Melometa:
        return MelometaModeName;
    case SourceMode::LocalOnly:
        break;
    }
    return LocalOnlyModeName;
}

// Whether the library is this PC's own: its files, playlists and likes, with
// the downloads of the other sources listed among them.
[[nodiscard]] constexpr bool keepsLibraryOnThisPc(SourceMode mode) noexcept
{
    return mode == SourceMode::LocalOnly || mode == SourceMode::Melometa;
}

// The name the library database knows a mode's data by. Melometa shares
// LocalOnly's: earlier versions accept only the three first names.
[[nodiscard]] constexpr QLatin1StringView databaseContextName(SourceMode mode) noexcept
{
    return keepsLibraryOnThisPc(mode) ? LocalOnlyModeName : sourceModeName(mode);
}

// Reads a stored, non-empty value: exactly "Account", "ApiKey" and
// "Melometa" (case and spaces count) name those modes; every other text,
// "LocalOnly" included, means LocalOnly. Versions without Melometa read its
// name as LocalOnly too. An empty or missing value is not read here: it is
// a first run (ModeService).
[[nodiscard]] inline SourceMode sourceModeFromStored(const QString& stored)
{
    if (stored == AccountModeName) {
        return SourceMode::Account;
    }
    if (stored == ApiKeyModeName) {
        return SourceMode::ApiKey;
    }
    if (stored == MelometaModeName) {
        return SourceMode::Melometa;
    }
    return SourceMode::LocalOnly;
}

} // namespace lmp::core::mode
