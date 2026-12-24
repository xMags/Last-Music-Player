#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUuid>

namespace lmp::test {

// One song for a made-up song list.
struct FixtureSong {
    QString title;
    QString artist;
    QString album;
    int listeners = 0;
    // The first credited artist when `artist` credits several.
    QString firstArtist = {};
};

// The id the fixture gives a name: the same name always gets the same one.
[[nodiscard]] inline QString fixtureId(const QString& name)
{
    return QUuid::createUuidV5(QUuid(), name).toString(QUuid::WithoutBraces);
}

// The lines of a song list as its file: a checksum, then the packed text.
[[nodiscard]] inline QByteArray packedLines(const QByteArray& lines)
{
    const QByteArray packed = qCompress(lines);
    return QCryptographicHash::hash(packed, QCryptographicHash::Sha256) + packed;
}

// A song list file, in the form SongList::read describes.
[[nodiscard]] inline QByteArray packedSongList(const QList<FixtureSong>& songs)
{
    const auto shortId = [](const QString& name) {
        return QString::fromLatin1(QUuid::createUuidV5(QUuid(), name).toRfc4122().toBase64(
            QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    };

    QStringList artistLines;
    QStringList albumLines;
    QStringList songLines;
    const auto lineOf = [](QStringList& lines, const QString& line) {
        if (!lines.contains(line)) {
            lines.append(line);
        }
        return lines.indexOf(line);
    };
    for (const FixtureSong& song : songs) {
        const bool alone = song.firstArtist.isEmpty();
        const qsizetype artist = lineOf(artistLines, QStringLiteral("%1\t%2\t%3")
                                                         .arg(shortId(alone ? song.artist : song.firstArtist), song.artist)
                                                         .arg(alone ? 1 : 0));
        const qsizetype album =
            song.album.isEmpty() ? -1 : lineOf(albumLines, QStringLiteral("%1\t123\t%2").arg(shortId(song.album), song.album));
        songLines.append(QStringLiteral("%1\t%2\t%3\t%4\t%5")
                             .arg(shortId(song.title + song.artist))
                             .arg(artist)
                             .arg(album)
                             .arg(song.listeners)
                             .arg(song.title));
    }
    const QString header = QStringLiteral("melometa-songs\t1\t%1\t%2\t%3")
                               .arg(artistLines.size())
                               .arg(albumLines.size())
                               .arg(songLines.size());
    const QStringList lines = QStringList{header} + artistLines + albumLines + songLines;
    return packedLines((lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
}

} // namespace lmp::test
