#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace lmp::ui {

// The three objects on each addon's card, by the addon's id: a small one, the large one
// and another small one. An addon keeps its objects while the list stays the same, and
// two addons have the same ones only when there are more addons than sets.
[[nodiscard]] QHash<QString, QStringList> addonCardPictures(QStringList addonIds);

} // namespace lmp::ui
