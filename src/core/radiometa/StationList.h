#pragma once

#include "core/async/Result.h"
#include "core/model/Track.h"

#include <QByteArray>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <optional>

// Radiometa's stations as the app's tracks. A station keeps an addon's address
// like any other (core::addon::addonSongIdentity()), with a name of its own in
// place of an addon's id, which is always a UUID.
namespace lmp::core::radiometa {

inline constexpr QLatin1StringView RadiometaId{"radiometa"};

// The stations in an answer of the directory that this app can play, each
// once, the best known first. Any thread.
[[nodiscard]] Result<QList<Track>> stationsIn(const QByteArray& answer, qsizetype limit);

// What the directory calls the station; nothing for any other track.
[[nodiscard]] std::optional<QString> radiometaStationId(const Track& track);
[[nodiscard]] bool isRadiometaStation(const Track& track);

} // namespace lmp::core::radiometa
