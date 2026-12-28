#include "core/addon/AddonAbility.h"

#include <QLatin1StringView>

#include <array>
#include <utility>

namespace lmp::core::addon {

namespace {

constexpr std::array<std::pair<AddonAbility, QLatin1StringView>, 14> kNames{{
    {AddonAbility::Search, QLatin1StringView("search")},
    {AddonAbility::Pages, QLatin1StringView("pages")},
    {AddonAbility::Radio, QLatin1StringView("radio")},
    {AddonAbility::HomeRows, QLatin1StringView("home")},
    {AddonAbility::Moods, QLatin1StringView("moods")},
    {AddonAbility::Import, QLatin1StringView("import")},
    {AddonAbility::Lyrics, QLatin1StringView("lyrics")},
    {AddonAbility::Download, QLatin1StringView("download")},
    {AddonAbility::Skips, QLatin1StringView("skips")},
    {AddonAbility::Podcasts, QLatin1StringView("podcasts")},
    {AddonAbility::Stations, QLatin1StringView("stations")},
    {AddonAbility::Match, QLatin1StringView("match")},
    {AddonAbility::Stream, QLatin1StringView("stream")},
    {AddonAbility::Prepare, QLatin1StringView("prepare")},
}};

constexpr AddonAbilities kNeedStream = AddonAbility::Match | AddonAbility::Prepare | AddonAbility::Download
    | AddonAbility::Skips | AddonAbility::Podcasts | AddonAbility::Stations;
// Their playlists open on pages.
constexpr AddonAbilities kNeedPages = AddonAbility::Moods;
constexpr AddonAbilities kOnlyAdd = AddonAbility::Stream | AddonAbility::Prepare | AddonAbility::Download
    | AddonAbility::Skips | AddonAbility::Pages;

} // namespace

AddonAbilities abilitiesFrom(const QJsonArray& names)
{
    AddonAbilities abilities;
    for (const auto& [ability, name] : kNames) {
        abilities.setFlag(ability, names.contains(name));
    }
    if (!abilities.testFlag(AddonAbility::Stream)) {
        abilities &= ~kNeedStream;
    }
    if (!abilities.testFlag(AddonAbility::Pages)) {
        abilities &= ~kNeedPages;
    }
    return abilities;
}

QJsonArray abilityNames(AddonAbilities abilities)
{
    QJsonArray names;
    for (const auto& [ability, name] : kNames) {
        if (abilities.testFlag(ability)) {
            names.append(name);
        }
    }
    return names;
}

bool areUseful(AddonAbilities abilities)
{
    return (abilities & ~kOnlyAdd) != AddonAbilities();
}

} // namespace lmp::core::addon
