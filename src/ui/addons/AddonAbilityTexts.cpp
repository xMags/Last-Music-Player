#include "ui/addons/AddonAbilityTexts.h"

#include <QCoreApplication>
#include <QVariantMap>

namespace lmp::ui {

namespace {

using core::addon::AddonAbilities;
using core::addon::AddonAbility;

[[nodiscard]] QString text(const char* source)
{
    return QCoreApplication::translate("AddonAbility", source);
}

} // namespace

QVariantList addonAbilityLabels(AddonAbilities abilities)
{
    QVariantList labels;
    const auto add = [abilities, &labels](AddonAbilities needed, const char* icon, const char* label) {
        if (abilities.testAnyFlags(needed)) {
            labels.append(QVariantMap{{QStringLiteral("icon"), QString::fromLatin1(icon)},
                                      {QStringLiteral("label"), text(label)}});
        }
    };
    add(AddonAbility::Search, "browse", QT_TRANSLATE_NOOP("AddonAbility", "Search"));
    add(AddonAbility::HomeRows | AddonAbility::Moods, "home", QT_TRANSLATE_NOOP("AddonAbility", "Home"));
    add(AddonAbility::Radio, "infinity", QT_TRANSLATE_NOOP("AddonAbility", "Similar songs"));
    add(AddonAbility::Lyrics, "lyrics", QT_TRANSLATE_NOOP("AddonAbility", "Lyrics"));
    add(AddonAbility::Download, "download", QT_TRANSLATE_NOOP("AddonAbility", "Downloads"));
    add(AddonAbility::Import, "playlist-add", QT_TRANSLATE_NOOP("AddonAbility", "Imports"));
    add(AddonAbility::Podcasts, "nav-podcasts", QT_TRANSLATE_NOOP("AddonAbility", "Podcasts"));
    add(AddonAbility::Stations, "radio", QT_TRANSLATE_NOOP("AddonAbility", "Live radio"));
    return labels;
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
