#pragma once

#include "core/async/Result.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QtGlobal>

namespace lmp::core::melometa {

// What the host of Melometa's lists offers, read from its index:
//   {"format": 1,
//    "daily": file, "songs": file, "countries": {"in": file}}
//   file: {"path": "daily-0123456789ab.json", "sha256": <64 hex digits>, "bytes": 123456}
struct ListsIndex {
    static constexpr qint64 MaxBytes = 256LL * 1024;

    struct File {
        // Below the index's own folder.
        QString path;
        // Lowercase hex digits.
        QByteArray sha256;
        qint64 bytes = 0;
    };

    File daily;
    File songs;
    // By country code.
    QHash<QString, File> countries;
};

// The host is not trusted: InvalidResponse when any part is not exactly as
// described, a path is not one of the known names, or a file is larger than
// the app reads.
[[nodiscard]] Result<ListsIndex> parseListsIndex(const QByteArray& payload);

} // namespace lmp::core::melometa
