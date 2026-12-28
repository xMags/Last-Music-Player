#pragma once

#include <QLatin1StringView>
#include <QString>

namespace lmp::core::mode {

// Where remote music comes from. Stored in Settings.json under the key
// RemoteAccessMode with exactly the names below; installed versions read the
// same value, so the names must never change.
enum class SourceMode {
    // Only files on this PC, because the user switched the rest off.
    LocalOnly,
    // The signed-in account service.
    Account,
    // No account is signed in: addons find the music, beside the files on
    // this PC.
    Addons,
};

inline constexpr QLatin1StringView LocalOnlyModeName{"LocalOnly"};
inline constexpr QLatin1StringView AccountModeName{"Account"};
inline constexpr QLatin1StringView AddonsModeName{"Addons"};
// Earlier versions could also reach a music server with an address and an API
// key. Settings and download keys they left behind still carry this name.
inline constexpr QLatin1StringView RetiredApiKeyModeName{"ApiKey"};

// The stored name of a mode.
[[nodiscard]] constexpr QLatin1StringView sourceModeName(SourceMode mode) noexcept
{
    switch (mode) {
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

// Reads a stored, non-empty value: exactly "Account" and "Addons" (case and
// spaces count) name those modes; every other text, "LocalOnly" included,
// means LocalOnly. Versions without addons read their name as LocalOnly too.
// Not read here: an empty or missing value, which is a first run, and the
// retired API key mode (both ModeService).
[[nodiscard]] inline SourceMode sourceModeFromStored(const QString& stored)
{
    if (stored == AccountModeName) {
        return SourceMode::Account;
    }
    if (stored == AddonsModeName) {
        return SourceMode::Addons;
    }
    return SourceMode::LocalOnly;
}

} // namespace lmp::core::mode
