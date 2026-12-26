#include "core/addon/AddonSongMatch.h"

#include "core/library/SameSong.h"

#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <cmath>

namespace lmp::core::addon {

namespace {

using Words = QSet<QString>;

// Words upload titles add that say nothing about the recording.
const Words& uploadWords()
{
    static const Words words{
        QStringLiteral("official"), QStringLiteral("video"),  QStringLiteral("audio"),      QStringLiteral("music"),
        QStringLiteral("lyric"),    QStringLiteral("lyrics"), QStringLiteral("visualizer"), QStringLiteral("mv"),
        QStringLiteral("m"),        QStringLiteral("v"),      QStringLiteral("hd"),         QStringLiteral("hq"),
        QStringLiteral("4k"),       QStringLiteral("feat"),   QStringLiteral("ft"),         QStringLiteral("featuring"),
        QStringLiteral("with"),     QStringLiteral("and"),    QStringLiteral("x"),          QStringLiteral("topic"),
    };
    return words;
}

// Words of a changed recording, beside the ones SongKey::variants knows.
const Words& changedWords()
{
    static const Words words{
        QStringLiteral("version"), QStringLiteral("edit"),      QStringLiteral("mix"),  QStringLiteral("nightcore"),
        QStringLiteral("boost"),   QStringLiteral("boosted"),   QStringLiteral("loop"), QStringLiteral("hour"),
        QStringLiteral("hours"),   QStringLiteral("extended"),  QStringLiteral("demo"), QStringLiteral("reaction"),
        QStringLiteral("tutorial"), QStringLiteral("speed"),    QStringLiteral("tour"), QStringLiteral("rehearsal"),
    };
    return words;
}

[[nodiscard]] Words wordsOf(const QString& text)
{
    const QStringList words = comparableText(text).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return Words(words.cbegin(), words.cend());
}

[[nodiscard]] QString withoutBrackets(const QString& text)
{
    static const QRegularExpression brackets(QStringLiteral(R"([[(][^\])]*[\])])"));
    QString bare = text;
    return bare.replace(brackets, QStringLiteral(" "));
}

[[nodiscard]] QString withoutSpaces(const QString& text)
{
    return comparableText(text).remove(QLatin1Char(' '));
}

[[nodiscard]] Words mainArtistNames(const QString& artist)
{
    Words names;
    for (const QString& name : mainArtists(artist)) {
        names.insert(withoutSpaces(name));
    }
    return names;
}

// Chinese and Japanese are written without spaces, so a name there has no
// word borders to look for.
[[nodiscard]] bool isWrittenWithoutSpaces(const QString& name)
{
    return std::any_of(name.cbegin(), name.cend(), [](QChar character) {
        return character.script() == QChar::Script_Han || character.script() == QChar::Script_Hiragana
            || character.script() == QChar::Script_Katakana;
    });
}

[[nodiscard]] bool holdsName(const QString& title, const QString& name)
{
    if (isWrittenWithoutSpaces(name)) {
        return withoutSpaces(title).contains(withoutSpaces(name));
    }
    const QString spaced = QLatin1Char(' ') + comparableText(title) + QLatin1Char(' ');
    return spaced.contains(QLatin1Char(' ') + name + QLatin1Char(' '));
}

// What is asked for, read once for all songs offered.
class WantedSong {
public:
    explicit WantedSong(const Track& track)
        : m_key(songKey(track.title, track.artist))
        , m_name(m_key.name.isEmpty() ? comparableText(track.title) : m_key.name)
        , m_artist(withoutSpaces(firstCreditedArtist(track.artist)))
        , m_mainArtists(mainArtistNames(track.artist))
        , m_titleWords(wordsOf(track.title))
        , m_artistWords(wordsOf(track.artist))
        , m_seconds(track.durationSeconds)
    {
    }

    [[nodiscard]] bool matches(const AddonSong& song) const
    {
        return namesSongAndArtist(song) && isSameKind(song) && lengthAgrees(song);
    }

    // Words of the wanted title that the song's title leaves out.
    [[nodiscard]] qsizetype missingWords(const AddonSong& song) const
    {
        return (m_titleWords - wordsOf(song.title)).size();
    }

private:
    [[nodiscard]] bool namesSongAndArtist(const AddonSong& song) const
    {
        if (m_name.isEmpty() || m_artist.isEmpty()) {
            return false;
        }
        return holdsName(song.title, m_name) && namesArtist(song);
    }

    [[nodiscard]] bool namesArtist(const AddonSong& song) const
    {
        // Without spaces: channels run names together ("ExampleArtistVEVO").
        if (withoutSpaces(song.artist).contains(m_artist) || withoutSpaces(song.title).contains(m_artist)) {
            return true;
        }
        // Sources order the singers of a duet differently, or name only one of
        // them. The whole name must agree: "Fire" is not "Example Fire".
        return mainArtistNames(song.artist).intersects(m_mainArtists);
    }

    [[nodiscard]] bool isSameKind(const AddonSong& song) const
    {
        const Words added = wordsOf(song.title) - m_titleWords;
        return songKey(song.title, song.artist).variants == m_key.variants && !added.intersects(changedWords());
    }

    [[nodiscard]] bool lengthAgrees(const AddonSong& song) const
    {
        if (m_seconds <= 0 || song.durationMs <= 0) {
            return !hasUnexplainedWords(song);
        }
        const double songSeconds = static_cast<double>(song.durationMs) / 1000.0;
        return std::abs(m_seconds - songSeconds) <= static_cast<double>(LengthTolerance.count());
    }

    [[nodiscard]] bool hasUnexplainedWords(const AddonSong& song) const
    {
        const Words known = m_titleWords | m_artistWords | wordsOf(song.artist) | uploadWords();
        // "Song | Film | Singers": only the part with the name matters.
        const QStringList parts = withoutBrackets(song.title).split(QLatin1Char('|'));
        return std::none_of(parts.cbegin(), parts.cend(), [this, &known](const QString& part) {
            return holdsName(part, m_name) && isExplained(wordsOf(part) - known);
        });
    }

    [[nodiscard]] bool isExplained(const Words& extraWords) const
    {
        // Beside a Chinese or Japanese name, Latin words are its translation.
        const bool translated = isWrittenWithoutSpaces(m_name);
        return std::all_of(extraWords.cbegin(), extraWords.cend(), [translated](const QString& word) {
            return translated && !isWrittenWithoutSpaces(word);
        });
    }

    SongKey m_key;
    QString m_name;
    QString m_artist;
    Words m_mainArtists;
    Words m_titleWords;
    Words m_artistWords;
    double m_seconds = 0;
};

} // namespace

QList<AddonSong> matchingSongs(const Track& wanted, const QList<AddonSong>& offered)
{
    const WantedSong song(wanted);
    QList<AddonSong> matches;
    for (const AddonSong& candidate : offered) {
        if (song.matches(candidate)) {
            matches.append(candidate);
        }
    }
    std::stable_sort(matches.begin(), matches.end(), [&song](const AddonSong& left, const AddonSong& right) {
        return song.missingWords(left) < song.missingWords(right);
    });
    return matches;
}

} // namespace lmp::core::addon
