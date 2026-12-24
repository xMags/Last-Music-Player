#pragma once

#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QList>
#include <QtGlobal>

namespace lmp::ui {

// The songs among the first `limit` entries of a shelf.
[[nodiscard]] inline QList<core::Track> songsOf(const core::catalog::Shelf& shelf, qsizetype limit)
{
    QList<core::Track> songs;
    for (const core::catalog::CatalogItem& item : shelf.items.mid(0, limit)) {
        if (item.track) {
            songs.append(*item.track);
        }
    }
    return songs;
}

} // namespace lmp::ui
