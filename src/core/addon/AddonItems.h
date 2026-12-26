#pragma once

#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <optional>

// Readers for the songs, albums and the rest inside an addon's answers. An
// entry that lacks what it needs, or comes a second time, is left out; text
// is cut to a sensible length.
namespace lmp::core::addon {

// The addon that gave an answer: its id in this app and its address.
struct AddonHost {
    QString addonId;
    QString baseUrl;
};

inline constexpr qsizetype MaxTitleLength = 80;
inline constexpr qsizetype MaxTextLength = 300;
inline constexpr qsizetype MaxDescriptionLength = 4000;

// The text with its spaces tidied.
[[nodiscard]] QString textOf(const QJsonValue& value, qsizetype maxLength);
// The same with its line breaks kept.
[[nodiscard]] QString paragraphsOf(const QJsonValue& value, qsizetype maxLength);
// The entry's id as it came, since it is sent back; empty when it is missing
// or too long.
[[nodiscard]] QString idOf(const QJsonObject& object);

[[nodiscard]] QList<Track> songsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit);
[[nodiscard]] QList<Track> episodesOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit);
[[nodiscard]] QList<Track> stationsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit);

[[nodiscard]] QList<catalog::CatalogItem> albumsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit);
[[nodiscard]] QList<catalog::CatalogItem> artistsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit);
[[nodiscard]] QList<catalog::CatalogItem> playlistsOf(const QJsonValue& entries, const AddonHost& host,
                                                      qsizetype limit);
[[nodiscard]] QList<catalog::CatalogItem> podcastsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit);

// One of each, for the page it heads.
[[nodiscard]] std::optional<catalog::CatalogItem> albumOf(const QJsonObject& object, const AddonHost& host);
[[nodiscard]] std::optional<catalog::CatalogItem> artistOf(const QJsonObject& object, const AddonHost& host);
[[nodiscard]] std::optional<catalog::CatalogItem> playlistOf(const QJsonObject& object, const AddonHost& host);
[[nodiscard]] std::optional<catalog::CatalogItem> podcastOf(const QJsonObject& object, const AddonHost& host);

// Whether two artists or albums are called the same.
[[nodiscard]] bool isSameName(const QString& left, const QString& right);

// Songs as cards.
[[nodiscard]] QList<catalog::CatalogItem> songCards(const QList<Track>& songs);

} // namespace lmp::core::addon
