#pragma once

#include <QString>

namespace lmp::core {
class SettingsStore;
}

namespace lmp::core::melometa {

// Two lowercase letters, as the country files are named.
[[nodiscard]] bool isCountryCode(const QString& code);

// The country whose artists Melometa's Home shows: the one the user picked,
// or the PC's own until they pick. GUI thread only.
class HomeCountry {
public:
    // `settings` outlives this. `ownCountry` is the PC's region ("IN").
    HomeCountry(SettingsStore& settings, const QString& ownCountry);

    // Lowercase, or empty for the whole world.
    [[nodiscard]] QString wanted() const;
    // Keeps the choice; empty for the whole world.
    void choose(const QString& country);

private:
    SettingsStore& m_settings;
    const QString m_ownCountry;
};

} // namespace lmp::core::melometa
