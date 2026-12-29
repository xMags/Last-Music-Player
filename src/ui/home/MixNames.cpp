#include "ui/home/MixNames.h"

#include "core/library/HomeMixBuilder.h"

#include <QCoreApplication>

namespace lmp::ui {

MixNames namesOf(const core::HomeMix& mix)
{
    if (mix.genre.isEmpty()) {
        return {.label = QString(), .title = mix.title};
    }
    return {.label = QCoreApplication::translate("lmp::ui::HomeViewModel", "Daily mix"), .title = mix.genre};
}

} // namespace lmp::ui
