#include "core/stations/StationSound.h"

#include <QCoreApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <array>

namespace lmp::core::stations {

namespace {

struct SoundRule {
    Sound sound;
    const char* label;
    // The words that mean it, between word borders. Its own label is among them.
    const char* words;
};

// A name with the words of several belongs to the first.
constexpr std::array kRules{
    SoundRule{Sound::Christmas, QT_TRANSLATE_NOOP("StationSound", "Christmas"),
              "christmas|xmas|weihnacht\\w*|navidad|natal|noel"},
    SoundRule{Sound::Devotional, QT_TRANSLATE_NOOP("StationSound", "Devotional"),
              "devotional|bhakti|bhajans?|gurbani|kirtan|quran|islamic|gospel|christian\\w*|worship|spiritual"
              "|religious|religion|temple|vedic|catholic|bible|church"},
    SoundRule{Sound::News, QT_TRANSLATE_NOOP("StationSound", "News"),
              "news|samachar|aaj tak|information|bbc world service|lbc|noticias"},
    SoundRule{Sound::Sports, QT_TRANSLATE_NOOP("StationSound", "Sports"), "sports?|talksport|cricket|football|espn"},
    SoundRule{Sound::Drama, QT_TRANSLATE_NOOP("StationSound", "Comedy and drama"),
              "comedy|drama|theatre|audiobooks?|old time radio"},
    SoundRule{Sound::Kids, QT_TRANSLATE_NOOP("StationSound", "Kids"), "kids|children|kinder\\w*"},
    SoundRule{Sound::Talk, QT_TRANSLATE_NOOP("StationSound", "Talk"), "talk|speech|podcasts?|npr|debate"},
    SoundRule{Sound::Punjabi, QT_TRANSLATE_NOOP("StationSound", "Punjabi"), "punjabi|bhangra"},
    SoundRule{Sound::Tamil, QT_TRANSLATE_NOOP("StationSound", "Tamil"), "tamil|kollywood|chennai"},
    SoundRule{Sound::Malayalam, QT_TRANSLATE_NOOP("StationSound", "Malayalam"),
              "malayalam|malayali|kerala|mollywood|kochi"},
    SoundRule{Sound::Kannada, QT_TRANSLATE_NOOP("StationSound", "Kannada"), "kannada|bengaluru|bangalore"},
    SoundRule{Sound::Telugu, QT_TRANSLATE_NOOP("StationSound", "Telugu"), "telugu|tollywood|hyderabad"},
    SoundRule{Sound::Bengali, QT_TRANSLATE_NOOP("StationSound", "Bengali"), "bengali|bangla|kolkata"},
    SoundRule{Sound::Marathi, QT_TRANSLATE_NOOP("StationSound", "Marathi"), "marathi|pune"},
    SoundRule{Sound::Gujarati, QT_TRANSLATE_NOOP("StationSound", "Gujarati"), "gujarati|gujarat"},
    SoundRule{Sound::IndianClassical, QT_TRANSLATE_NOOP("StationSound", "Indian classical"),
              "indian classical|carnatic|hindustani|raag\\w*|sitar"},
    SoundRule{Sound::Ghazal, QT_TRANSLATE_NOOP("StationSound", "Ghazal and Sufi"), "ghazals?|sufi|qawwali|mehfil"},
    SoundRule{Sound::OldHindi, QT_TRANSLATE_NOOP("StationSound", "Old Hindi"),
              "old hindi|vividh|purane|retro hindi|hindi (?:gold|retro)|evergreen hindi|kishore ?\\w*|rafi|lata"
              "|mukesh|kumar sanu"},
    SoundRule{Sound::Bollywood, QT_TRANSLATE_NOOP("StationSound", "Bollywood"),
              "\\w*bollywood\\w*|bolly\\w*|hindi (?:songs?|hits|music|fm|radio)|filmy|desi|mirchi\\w*"},
    SoundRule{Sound::TwoThousands, QT_TRANSLATE_NOOP("StationSound", "2000s"), "00s|2000'?s"},
    SoundRule{Sound::Nineties, QT_TRANSLATE_NOOP("StationSound", "1990s"), "(?:19)?90'?s"},
    SoundRule{Sound::Eighties, QT_TRANSLATE_NOOP("StationSound", "1980s"), "(?:19)?80'?s|80s80s"},
    SoundRule{Sound::Seventies, QT_TRANSLATE_NOOP("StationSound", "1970s"), "(?:19)?70'?s"},
    SoundRule{Sound::Sixties, QT_TRANSLATE_NOOP("StationSound", "1960s"), "(?:19)?60'?s"},
    SoundRule{Sound::Reggae, QT_TRANSLATE_NOOP("StationSound", "Reggae"), "reggae|dub|ska|dancehall"},
    SoundRule{Sound::Metal, QT_TRANSLATE_NOOP("StationSound", "Metal"), "metal|hard rock"},
    SoundRule{Sound::HipHop, QT_TRANSLATE_NOOP("StationSound", "Hip-hop"), "hip.?hop|rap"},
    SoundRule{Sound::Jazz, QT_TRANSLATE_NOOP("StationSound", "Jazz"), "jazz|blues|swing"},
    SoundRule{Sound::Classical, QT_TRANSLATE_NOOP("StationSound", "Classical"),
              "classical|orchestral|opera|classic fm|klassik"},
    SoundRule{Sound::Country, QT_TRANSLATE_NOOP("StationSound", "Country"),
              "country|folk|americana|bluegrass|sertanejo"},
    SoundRule{Sound::Latin, QT_TRANSLATE_NOOP("StationSound", "Latin"),
              "latin\\w*|salsa|reggaeton|tropical|bachata|cumbia|samba\\w*|pagode"},
    SoundRule{Sound::Sleep, QT_TRANSLATE_NOOP("StationSound", "Sleep"), "sleep|ambient|meditation"},
    SoundRule{Sound::Chill, QT_TRANSLATE_NOOP("StationSound", "Chill"),
              "chill\\w*|lounge|downtempo|lo-?fi|easy listening|relax\\w*"},
    SoundRule{Sound::LoveSongs, QT_TRANSLATE_NOOP("StationSound", "Love songs"),
              "love|romantic\\w*|romance|ballads?"},
    SoundRule{Sound::Oldies, QT_TRANSLATE_NOOP("StationSound", "Oldies"),
              "oldies|(?:19)?[45]0'?s|big band|nostalgi\\w*|classic hits"},
    SoundRule{Sound::Soul, QT_TRANSLATE_NOOP("StationSound", "Soul"), "soul|funk\\w*|rnb|r&b|motown"},
    SoundRule{Sound::Soundtracks, QT_TRANSLATE_NOOP("StationSound", "Soundtracks"),
              "soundtracks?|film music|movies?|musicals?"},
    SoundRule{Sound::Dance, QT_TRANSLATE_NOOP("StationSound", "Dance"), "dance|eurodance|club|house|disco|party"},
    SoundRule{Sound::Electronic, QT_TRANSLATE_NOOP("StationSound", "Electronic"),
              "electro\\w*|techno|trance|edm|synth\\w*"},
    SoundRule{Sound::Rock, QT_TRANSLATE_NOOP("StationSound", "Rock"), "rock|indie|alternative|punk"},
    SoundRule{Sound::Pop, QT_TRANSLATE_NOOP("StationSound", "Pop"), "pop|hits|top ?\\d0\\d?|charts?|k-?pop"},
};

constexpr qsizetype kMaxLanguages = 3;
constexpr qsizetype kMaxTags = 12;
constexpr qsizetype kMaxWordLength = 100;
constexpr qsizetype kSoundsInLine = 2;
constexpr QLatin1StringView kSeparator{", "};
constexpr QLatin1StringView kHindi{"Hindi"};

[[nodiscard]] const SoundRule* ruleOf(Sound sound)
{
    const auto rule = std::ranges::find(kRules, sound, &SoundRule::sound);
    return rule == kRules.end() ? nullptr : &*rule;
}

[[nodiscard]] const QList<QRegularExpression>& patterns()
{
    static const QList<QRegularExpression> compiled = [] {
        QList<QRegularExpression> list;
        for (const SoundRule& rule : kRules) {
            list.append(QRegularExpression(
                QStringLiteral("(?<![a-z0-9])(?:%1)(?![a-z0-9])").arg(QLatin1StringView(rule.words))));
        }
        return list;
    }();
    return compiled;
}

[[nodiscard]] Sound soundIn(const QString& text)
{
    const QString words = text.toLower();
    const auto found = std::ranges::find_if(
        patterns(), [&words](const QRegularExpression& pattern) { return pattern.match(words).hasMatch(); });
    if (found == patterns().cend()) {
        return Sound::Unknown;
    }
    return kRules.at(static_cast<std::size_t>(found - patterns().cbegin())).sound;
}

// Directories sort tags by letter, so the sound that most of them mean counts, not the
// first; of equals, the one named first.
[[nodiscard]] QList<Sound> soundsByVotes(const QStringList& tags)
{
    QList<Sound> sounds;
    QHash<Sound, int> votes;
    for (const QString& tag : tags) {
        const Sound sound = soundIn(tag);
        if (sound != Sound::Unknown && votes[sound]++ == 0) {
            sounds.append(sound);
        }
    }
    std::ranges::stable_sort(sounds, std::ranges::greater{}, [&votes](Sound sound) { return votes.value(sound); });
    return sounds;
}

// Indian stations are told apart by language more than by kind of music.
[[nodiscard]] Sound soundOfLanguage(const QString& language)
{
    const Sound sound = soundIn(language);
    return sound >= Sound::Punjabi && sound <= Sound::Gujarati ? sound : Sound::Unknown;
}

[[nodiscard]] QStringList wordsIn(const QJsonValue& entries, qsizetype limit)
{
    QStringList words;
    for (const QJsonValue& entry : entries.toArray()) {
        const QString word = entry.toString().trimmed().left(kMaxWordLength);
        if (!word.isEmpty() && words.size() < limit) {
            words.append(word);
        }
    }
    return words;
}

[[nodiscard]] QString withCapital(const QString& text)
{
    return text.left(1).toUpper() + text.sliced(qMin(qsizetype{1}, text.size()));
}

} // namespace

QList<Sound> allSounds()
{
    QList<Sound> sounds;
    for (const SoundRule& rule : kRules) {
        sounds.append(rule.sound);
    }
    return sounds;
}

QString soundLabel(Sound sound)
{
    const SoundRule* rule = ruleOf(sound);
    return rule == nullptr ? QString() : QString::fromLatin1(rule->label);
}

QString soundName(Sound sound)
{
    const SoundRule* rule = ruleOf(sound);
    return rule == nullptr ? QString() : QCoreApplication::translate("StationSound", rule->label);
}

QString stationLine(const QStringList& languages, const QStringList& tags)
{
    // One of several languages says little.
    const QString language = languages.size() == 1 ? withCapital(languages.first().trimmed()) : QString();
    QList<Sound> sounds = soundsByVotes(tags);
    if (const Sound spoken = soundOfLanguage(language); spoken != Sound::Unknown) {
        sounds.removeAll(spoken);
        sounds.prepend(spoken);
    }

    const bool isHindi = language == kHindi;
    QStringList parts;
    for (const Sound sound : sounds.first(qMin(sounds.size(), isHindi ? kSoundsInLine - 1 : kSoundsInLine))) {
        parts.append(soundLabel(sound));
    }
    if (isHindi || parts.isEmpty()) {
        parts.append(language);
    }
    return parts.join(kSeparator);
}

QString stationLineOf(const QJsonObject& station)
{
    return stationLine(wordsIn(station.value(QLatin1StringView("languages")), kMaxLanguages),
                       wordsIn(station.value(QLatin1StringView("tags")), kMaxTags));
}

Sound soundOf(const QString& name, const QString& line)
{
    if (const Sound sound = soundIn(name); sound != Sound::Unknown) {
        return sound;
    }
    return soundsByVotes(line.split(QLatin1Char(','))).value(0, Sound::Unknown);
}

} // namespace lmp::core::stations
