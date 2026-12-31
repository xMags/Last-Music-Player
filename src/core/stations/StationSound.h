#pragma once

#include <QList>
#include <QString>
#include <QStringList>

class QJsonObject;

namespace lmp::core::stations {

// What a station plays: a kind of music, a time, a language or the spoken word.
enum class Sound {
    Unknown,
    Christmas,
    Devotional,
    News,
    Sports,
    Drama,
    Kids,
    Talk,
    Punjabi,
    Tamil,
    Malayalam,
    Kannada,
    Telugu,
    Bengali,
    Marathi,
    Gujarati,
    IndianClassical,
    Ghazal,
    OldHindi,
    Bollywood,
    TwoThousands,
    Nineties,
    Eighties,
    Seventies,
    Sixties,
    Reggae,
    Metal,
    HipHop,
    Jazz,
    Classical,
    Country,
    Latin,
    Sleep,
    Chill,
    LoveSongs,
    Oldies,
    Soul,
    Soundtracks,
    Dance,
    Electronic,
    Rock,
    Pop,
};

// Every one but Unknown.
[[nodiscard]] QList<Sound> allSounds();
// "old-hindi", as devices name it to each other; empty for Unknown.
[[nodiscard]] QString soundId(Sound sound);
// "Old Hindi", in English and in the app's language.
[[nodiscard]] QString soundLabel(Sound sound);
[[nodiscard]] QString soundName(Sound sound);

// The line under a station's name, from what a directory knows of it: "Jazz, Chill",
// "Tamil", or "German" when only the language is known. Always in English, as it is
// saved with the station. Empty when nothing is known.
[[nodiscard]] QString stationLine(const QStringList& languages, const QStringList& tags);
// The same for a station in an answer, which lists both as `languages` and `tags`.
[[nodiscard]] QString stationLineOf(const QJsonObject& station);

// By the name, and else by the line under it: that of stationLine(), or a directory's
// own tags with commas between them.
[[nodiscard]] Sound soundOf(const QString& name, const QString& line);

} // namespace lmp::core::stations
