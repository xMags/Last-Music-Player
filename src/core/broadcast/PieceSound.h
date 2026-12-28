#pragma once

#include <QByteArray>

namespace lmp::core::broadcast {

// Takes the sound, MP3 or AAC frames, out of one small file of a broadcast. The
// file holds nothing else, or is a transport stream (MPEG-TS) with maybe
// pictures and texts too. Empty when there is no such sound in it.
[[nodiscard]] QByteArray soundInPiece(const QByteArray& piece);

} // namespace lmp::core::broadcast
