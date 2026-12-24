#include "core/melometa/HomeCountry.h"

#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QLatin1StringView>

#include <algorithm>

namespace lmp::core::melometa {

namespace {

// Stored for the whole world, because an empty setting means no choice yet.
constexpr QLatin1StringView kWorldwide{"world"};

[[nodiscard]] QString countryCodeOrNone(const QString& text)
{
    const QString code = text.trimmed().toLower();
    return isCountryCode(code) ? code : QString();
}

} // namespace

bool isCountryCode(const QString& code)
{
    return code.size() == 2 && std::all_of(code.cbegin(), code.cend(), [](QChar letter) {
        return letter >= QLatin1Char('a') && letter <= QLatin1Char('z');
    });
}

HomeCountry::HomeCountry(SettingsStore& settings, const QString& ownCountry)
    : m_settings(settings)
    , m_ownCountry(countryCodeOrNone(ownCountry))
{
}

QString HomeCountry::wanted() const
{
    const QString stored = m_settings.string(settings::keys::MelometaCountry);
    return stored.isEmpty() ? m_ownCountry : countryCodeOrNone(stored);
}

void HomeCountry::choose(const QString& country)
{
    const QString code = countryCodeOrNone(country);
    m_settings.setString(settings::keys::MelometaCountry, code.isEmpty() ? QString(kWorldwide) : code);
}

} // namespace lmp::core::melometa
