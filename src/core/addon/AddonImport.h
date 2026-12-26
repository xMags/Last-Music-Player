#pragma once

#include "core/async/Result.h"
#include "core/library/LinkImportService.h"

#include <QFuture>
#include <QString>

class QObject;

namespace lmp::core::addon {

class AddonClient;
class AddonList;

// The playlist or album behind a link, from the first addon that can read it.
// Answers arrive on `context`'s thread; `addons` and `client` outlive it.
[[nodiscard]] QFuture<Result<ImportedCollection>> importFromAddons(QObject* context, const AddonList& addons,
                                                                   AddonClient& client, const QString& link);

// What the listener reads when that failed.
[[nodiscard]] QString importFailureText(const Failure& failure);

} // namespace lmp::core::addon
