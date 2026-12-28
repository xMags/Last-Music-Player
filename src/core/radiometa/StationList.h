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

[[nodiscard]] bool isRadiometaStation(const Track& track);
// What the directory calls the station: one of Radiometa's, or one that a
// playback addon took from the same directory. Nothing for any other track.
[[nodiscard]] std::optional<QString> directoryStationId(const Track& track);

// With an id for the account's likes and history. The server knows a station
// by its address and answers with an id of its own.
[[nodiscard]] Track asAccountStation(Track station);

} // namespace lmp::core::radiometa
