#pragma once

#include "core/async/Result.h"
#include "core/melometa/MelometaClient.h"

#include <QFuture>
#include <QObject>
#include <QString>
#include <QStringList>

namespace lmp::core::melometa {

// Finds who wrote a song. MusicBrainz lists that with the written work, which
// only some of a song's recordings are linked to, so a few of them are tried.
//
// GUI thread only, where futures finish. `client` outlives this.
class Songwriters final : public QObject {
    Q_OBJECT

public:
    using Outcome = Result<QStringList>;

    static constexpr qsizetype MaxRecordings = 3;

    explicit Songwriters(MelometaClient& client, QObject* parent = nullptr);

    // Each writer once; empty when nobody is listed. Without asking, empty for
    // a song with no title or artist.
    [[nodiscard]] QFuture<Outcome> find(const QString& title, const QString& artist);

private:
    // The writers of the first of `recordingIds` that has any.
    [[nodiscard]] QFuture<Outcome> firstWriters(QStringList recordingIds);

    MelometaClient& m_client;
};

} // namespace lmp::core::melometa
