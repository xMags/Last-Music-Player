#include "platform/windows/WindowsUserRegion.h"

#include <array>

#include <windows.h>

namespace lmp::platform::windows {

QString userCountry()
{
    // Two letters, or three digits for a larger area such as the world.
    std::array<wchar_t, 8> name{};
    const int length = GetUserDefaultGeoName(name.data(), static_cast<int>(name.size()));
    constexpr int CountryLength = 3; // with the closing zero
    return length == CountryLength ? QString::fromWCharArray(name.data()) : QString();
}

} // namespace lmp::platform::windows
