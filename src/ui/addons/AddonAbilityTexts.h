#pragma once

#include "core/addon/AddonAbility.h"

#include <QStringList>
#include <QVariantList>

namespace lmp::ui {

// What a playback addon can do besides playing songs, for its card: maps of `icon` and
// `label` (a word or two).
[[nodiscard]] QVariantList addonAbilityLabels(core::addon::AddonAbilities abilities);

// The same as short sentences, for the dialog that adds the addon.
[[nodiscard]] QStringList addonAbilitySentences(core::addon::AddonAbilities abilities);

} // namespace lmp::ui
