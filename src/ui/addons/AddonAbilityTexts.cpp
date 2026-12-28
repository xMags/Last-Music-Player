#include "ui/addons/AddonAbilityTexts.h"

#include <QCoreApplication>

namespace lmp::ui {

namespace {

using core::addon::AddonAbilities;
using core::addon::AddonAbility;

[[nodiscard]] QString text(const char* source)
{
    return QCoreApplication::translate("AddonAbility", source);
}

} // namespace

QStringList addonAbilityNames(AddonAbilities abilities)
{
    QStringList names;
    const auto add = [abilities, &names](AddonAbilities needed, const char* name) {
        if (abilities.testAnyFlags(needed)) {
            names.append(text(name));
        }
    };
    add(AddonAbility::Match, QT_TRANSLATE_NOOP("AddonAbility", "Plays songs"));
    add(AddonAbility::Search, QT_TRANSLATE_NOOP("AddonAbility", "Search"));
    add(AddonAbility::HomeRows | AddonAbility::Moods, QT_TRANSLATE_NOOP("AddonAbility", "Home"));
    add(AddonAbility::Radio, QT_TRANSLATE_NOOP("AddonAbility", "Similar songs"));
    add(AddonAbility::Lyrics, QT_TRANSLATE_NOOP("AddonAbility", "Lyrics"));
    add(AddonAbility::Download, QT_TRANSLATE_NOOP("AddonAbility", "Downloads"));
    add(AddonAbility::Import, QT_TRANSLATE_NOOP("AddonAbility", "Imports"));
    add(AddonAbility::Podcasts, QT_TRANSLATE_NOOP("AddonAbility", "Podcasts"));
    add(AddonAbility::Stations, QT_TRANSLATE_NOOP("AddonAbility", "Live radio"));
    return names;
}

QStringList addonAbilitySentences(AddonAbilities abilities)
{
    QStringList sentences;
    const auto add = [abilities, &sentences](AddonAbilities needed, const char* sentence) {
        if (abilities.testAnyFlags(needed)) {
            sentences.append(text(sentence));
        }
    };
    add(AddonAbility::Match, QT_TRANSLATE_NOOP("AddonAbility", "Plays the songs you find"));
    add(AddonAbility::Search, QT_TRANSLATE_NOOP("AddonAbility", "Finds songs, albums, artists and playlists"));
    add(AddonAbility::HomeRows | AddonAbility::Moods,
        QT_TRANSLATE_NOOP("AddonAbility", "Fills Home with charts, moods and genres"));
    add(AddonAbility::Radio, QT_TRANSLATE_NOOP("AddonAbility", "Plays similar songs when the queue ends"));
    add(AddonAbility::Lyrics, QT_TRANSLATE_NOOP("AddonAbility", "Finds more lyrics"));
    add(AddonAbility::Download, QT_TRANSLATE_NOOP("AddonAbility", "Downloads songs to this PC"));
    add(AddonAbility::Import, QT_TRANSLATE_NOOP("AddonAbility", "Imports playlists from a link"));
    add(AddonAbility::Podcasts, QT_TRANSLATE_NOOP("AddonAbility", "Plays podcasts"));
    add(AddonAbility::Stations, QT_TRANSLATE_NOOP("AddonAbility", "Plays live radio stations"));
    return sentences;
}

} // namespace lmp::ui
