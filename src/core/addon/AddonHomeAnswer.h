#pragma once

#include "core/model/Track.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

namespace lmp::core::addon {

// One row of an addon's Home answer.
struct AddonRow {
    QString id;
    QString title;
    QList<Track> songs;
};

// The addon that gave an answer: its id in this app and its address.
struct AddonHost {
    QString addonId;
    QString baseUrl;
};

// The rows of an answer to GET /v1/home, in the addon's order: at most
// MaxRows with MaxSongsPerRow songs each. Rows and songs that lack what they
// need, or come a second time, are left out. Nothing when it is no such
// answer.
inline constexpr qsizetype MaxRows = 6;
inline constexpr qsizetype MaxSongsPerRow = 50;
[[nodiscard]] std::optional<QList<AddonRow>> parseHomeRows(const QByteArray& body, const AddonHost& host);

} // namespace lmp::core::addon
