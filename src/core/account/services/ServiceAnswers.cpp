#include "core/account/services/ServiceAnswers.h"

#include "core/account/services/ServiceHttp.h"
#include "core/account/services/ServiceLinks.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QSet>

namespace lmp::core::account::services {

namespace {

constexpr auto SessionEncoding = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;

[[nodiscard]] QString providerName(AccountServerKind kind)
{
    switch (kind) {
    case AccountServerKind::Jellyfin:
        return QStringLiteral("jellyfin");
    case AccountServerKind::Subsonic:
        return QStringLiteral("subsonic");
    case AccountServerKind::Emby:
        return QStringLiteral("emby");
    case AccountServerKind::Compatible:
        break;
    }
    return {};
}

} // namespace

QJsonObject songJson(const AccountServer& server, const ServiceSong& song)
{
    return {{QStringLiteral("id"), song.id},
            {QStringLiteral("title"), song.title},
            {QStringLiteral("artist"), song.artist},
            {QStringLiteral("album"), song.album},
            {QStringLiteral("genre"), song.genre},
            {QStringLiteral("artworkUrl"), coverLink(song.coverId)},
            {QStringLiteral("sourceKind"), QStringLiteral("remote")},
            {QStringLiteral("provider"), providerName(server.kind)},
            {QStringLiteral("sourceUrl"), songLink(server, song.id)},
            {QStringLiteral("catalogId"), song.id},
            {QStringLiteral("albumCatalogId"), song.albumId},
            {QStringLiteral("artistCatalogId"), song.artistId},
            {QStringLiteral("durationSec"), song.durationSeconds},
            {QStringLiteral("addedAt"), song.addedAt},
            {QStringLiteral("liked"), song.liked},
            {QStringLiteral("playCount"), song.playCount},
            {QStringLiteral("lastPlayedAt"), song.lastPlayedAt}};
}

QByteArray libraryAnswer(const AccountServer& server, const ServiceLibrary& library)
{
    QJsonArray tracks;
    QSet<QString> known;
    for (const ServiceSong& song : library.songs) {
        known.insert(song.id);
        tracks.append(songJson(server, song));
    }
    QJsonArray playlists;
    for (const ServicePlaylist& playlist : library.playlists) {
        QJsonArray songIds;
        for (const QString& songId : playlist.songIds) {
            if (known.contains(songId)) {
                songIds.append(songId);
            }
        }
        playlists.append(QJsonObject{{QStringLiteral("id"), playlist.id},
                                     {QStringLiteral("name"), playlist.name},
                                     {QStringLiteral("description"), playlist.description},
                                     {QStringLiteral("updatedAt"), playlist.updatedAt},
                                     {QStringLiteral("tracks"), songIds}});
    }
    return toJson({{QStringLiteral("tracks"), tracks}, {QStringLiteral("playlists"), playlists}});
}

QByteArray songsAnswer(const AccountServer& server, const QList<ServiceSong>& songs)
{
    QJsonArray results;
    for (const ServiceSong& song : songs) {
        results.append(songJson(server, song));
    }
    return toJson({{QStringLiteral("results"), results}});
}

QByteArray streamAnswer(const ServiceStream& stream)
{
    const QJsonObject audio{{QStringLiteral("codec"), stream.codec},
                            {QStringLiteral("bitDepth"), stream.bitDepth},
                            {QStringLiteral("sampleRate"), stream.sampleRate},
                            {QStringLiteral("bitrate"), stream.bitrate}};
    return toJson({{QStringLiteral("result"),
                    QJsonObject{{QStringLiteral("streamUrl"), stream.url}, {QStringLiteral("audio"), audio}}}});
}

QByteArray lyricsAnswer(const ServiceLyrics& lyrics)
{
    QJsonArray synced;
    for (const ServiceLyricLine& line : lyrics.synced) {
        synced.append(QJsonObject{{QStringLiteral("timeMs"), line.timeMs}, {QStringLiteral("text"), line.text}});
    }
    return toJson({{QStringLiteral("found"), !lyrics.plain.isEmpty() || !synced.isEmpty()},
                   {QStringLiteral("source"), QStringLiteral("library")},
                   {QStringLiteral("plain"), lyrics.plain},
                   {QStringLiteral("synced"), synced}});
}

QByteArray userAnswer(const ServiceUser& user)
{
    return toJson({{QStringLiteral("user"), QJsonObject{{QStringLiteral("id"), user.id},
                                                        {QStringLiteral("displayName"), user.name},
                                                        {QStringLiteral("username"), user.name}}}});
}

QString markOf(const QStringList& parts)
{
    const QByteArray text = parts.join(QChar(0x1F)).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex());
}

QString packSession(const QJsonObject& session)
{
    return QString::fromLatin1(toJson(session).toBase64(SessionEncoding));
}

QJsonObject unpackSession(const QString& bearer)
{
    return objectFrom(QByteArray::fromBase64(bearer.toLatin1(), SessionEncoding));
}

} // namespace lmp::core::account::services
