#pragma once

#include <QByteArray>
#include <QList>
#include <QUrl>
#include <QtGlobal>

#include <optional>

// Many big broadcasters send live radio as a list of small files, a few seconds
// of sound each (HLS). The list is asked for again and again, and names the new
// ones.
namespace lmp::core::broadcast {

struct PlaylistPiece {
    QUrl address;
    // Counts up from piece to piece.
    qint64 number = 0;
    double seconds = 0.0;
};

struct PiecePlaylist {
    QList<PlaylistPiece> pieces;
    // How long a piece is at most.
    double pieceSeconds = 0.0;
    // No more pieces will come.
    bool hasEnded = false;
};

// Whether an answer is a playlist: some servers call theirs plain text, so its
// name counts too.
[[nodiscard]] bool isPiecePlaylist(const QByteArray& contentType, const QUrl& address);

// Where to read on when `content` only names playlists of different quality:
// sound alone at its best, else the least pictures, as those are thrown away.
[[nodiscard]] std::optional<QUrl> bestVersionIn(const QByteArray& content, const QUrl& base);

// Nothing when it is no playlist, or its pieces can't simply be joined: they
// are locked, or parts of an MP4 file.
[[nodiscard]] std::optional<PiecePlaylist> parsePiecePlaylist(const QByteArray& content, const QUrl& base);

// The pieces to begin with: a little behind the newest, so that the next one is
// there in time. A recording begins at its start.
[[nodiscard]] QList<PlaylistPiece> piecesToStartWith(const PiecePlaylist& playlist);

// The pieces from number `next` on. A station that started over counts from the
// beginning again, and is joined anew; a list that is only a little behind is
// an old copy, and has none.
[[nodiscard]] QList<PlaylistPiece> piecesFrom(const PiecePlaylist& playlist, qint64 next);

} // namespace lmp::core::broadcast
