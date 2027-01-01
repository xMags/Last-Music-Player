#pragma once

#include "core/account/AccountServer.h"
#include "core/account/services/MusicService.h"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

// What a service said, written as the account API answers it
// (AccountMusicContract.h and lyrics/LyricsService.h read it back).
namespace lmp::core::account::services {

[[nodiscard]] QJsonObject songJson(const AccountServer& server, const ServiceSong& song);
// Songs of a playlist that the library does not have are left out.
[[nodiscard]] QByteArray libraryAnswer(const AccountServer& server, const ServiceLibrary& library);
[[nodiscard]] QByteArray songsAnswer(const AccountServer& server, const QList<ServiceSong>& songs);
[[nodiscard]] QByteArray streamAnswer(const ServiceStream& stream);
[[nodiscard]] QByteArray lyricsAnswer(const ServiceLyrics& lyrics);
[[nodiscard]] QByteArray userAnswer(const ServiceUser& user);

// Short, and the same only for the same parts in the same order.
[[nodiscard]] QString markOf(const QStringList& parts);

// A session as the one piece of text the app keeps and sends back, in the
// characters a bearer may have.
[[nodiscard]] QString packSession(const QJsonObject& session);
// An empty object for text that is no session.
[[nodiscard]] QJsonObject unpackSession(const QString& bearer);

} // namespace lmp::core::account::services
