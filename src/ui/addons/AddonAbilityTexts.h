#pragma once

#include "core/addon/AddonAbility.h"

#include <QStringList>

namespace lmp::ui {

// What a playback addon can do, for its card: a word or two each, playing
// songs first.
[[nodiscard]] QStringList addonAbilityNames(core::addon::AddonAbilities abilities);

// The same as short sentences, for the dialog that adds the addon.
[[nodiscard]] QStringList addonAbilitySentences(core::addon::AddonAbilities abilities);

} // namespace lmp::ui
