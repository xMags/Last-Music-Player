#include "ui/images/ArtworkList.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include "core/catalog/MusicGenres.h"
#include "core/model/ArtworkPlaceholder.h"
#include "ui/theme/ThemePalette.h"

namespace lmp::ui {

namespace {

constexpr int kGradientCount = static_cast<int>(kArtworkGradientCount);
constexpr QLatin1StringView kArtistPrefix{"artist:"};
// Only this app has these, so the shared list does not name them.
constexpr std::array kOwnMixCovers{QLatin1StringView("discovery-mix"), QLatin1StringView("braid"), QLatin1StringView("knot"),
                                   QLatin1StringView("rings"), QLatin1StringView("twist")};
constexpr std::array kOwnSpots{QLatin1StringView("addon-plug"), QLatin1StringView("cover-wall")};

struct OwnObject {
    QLatin1StringView name;
    QRgb edge;
    QRgb middle;
};
constexpr std::array kOwnObjects{
    OwnObject{QLatin1StringView("party"), 0xFF5A1FA8, 0xFFA04BF0},
    OwnObject{QLatin1StringView("romance"), 0xFF9C1B4A, 0xFFFF7D9D},
    OwnObject{QLatin1StringView("workout"), 0xFF1C4FB8, 0xFF5AA2FF},
    OwnObject{QLatin1StringView("focus"), 0xFF16654F, 0xFF3CC48F},
    OwnObject{QLatin1StringView("feel-good"), 0xFFB23A12, 0xFFFF9A4D},
    OwnObject{QLatin1StringView("sad"), 0xFF2B4468, 0xFF6F93C4},
    OwnObject{QLatin1StringView("energize"), 0xFFA01A5C, 0xFFF0508F},
    OwnObject{QLatin1StringView("commute"), 0xFF0D5F8F, 0xFF3FB1E6},
    OwnObject{QLatin1StringView("gaming"), 0xFF4324A0, 0xFF8C6CF5},
    OwnObject{QLatin1StringView("monsoon"), 0xFF135E5A, 0xFF48B8A6},
    OwnObject{QLatin1StringView("jukebox"), 0xFF0D5A62, 0xFF3CB8B2},
    OwnObject{QLatin1StringView("transistor"), 0xFFA8380F, 0xFFFF9250},
    OwnObject{QLatin1StringView("lava-lamp"), 0xFF521A86, 0xFFA562EA},
    OwnObject{QLatin1StringView("arcade"), 0xFF15377F, 0xFF4C8CF2},
    OwnObject{QLatin1StringView("compact-disc"), 0xFF17603F, 0xFF46B983},
    OwnObject{QLatin1StringView("flip-phone"), 0xFF8C1A52, 0xFFF0609C},
    OwnObject{QLatin1StringView("smartphone"), 0xFF7A4A06, 0xFFE6A532},
    OwnObject{QLatin1StringView("earbuds"), 0xFF3A2A9C, 0xFF8A78F0},
    OwnObject{QLatin1StringView("newspaper"), 0xFFA3271C, 0xFFFF6A4D},
    OwnObject{QLatin1StringView("jester-hat"), 0xFF6A1FB0, 0xFFB765FF},
    OwnObject{QLatin1StringView("magnifier"), 0xFF2B3A55, 0xFF6C86B5},
    OwnObject{QLatin1StringView("marble-column"), 0xFF7A4A06, 0xFFE6A532},
    OwnObject{QLatin1StringView("flask"), 0xFF0F5C63, 0xFF35B0AE},
    OwnObject{QLatin1StringView("microchip"), 0xFF1C4FB8, 0xFF5AA2FF},
    OwnObject{QLatin1StringView("briefcase"), 0xFF8A1A4A, 0xFFE0508A},
    OwnObject{QLatin1StringView("football"), 0xFF0B6B52, 0xFF38BD93},
    OwnObject{QLatin1StringView("open-book"), 0xFF9C1B4A, 0xFFFF7D9D},
    OwnObject{QLatin1StringView("speech-bubbles"), 0xFF3A2A9C, 0xFF8A78F0},
    OwnObject{QLatin1StringView("fruit"), 0xFFB23A12, 0xFFFF9A4D},
    OwnObject{QLatin1StringView("graduation-cap"), 0xFF173D7A, 0xFF3F7FD6},
    OwnObject{QLatin1StringView("palette"), 0xFF17603F, 0xFF46B983},
    OwnObject{QLatin1StringView("candle"), 0xFF7A1640, 0xFFD8497F},
};

// Any other mood is looked up among the genres.
struct MoodWord {
    QLatin1StringView word;
    QLatin1StringView object;
};
constexpr std::array kMoodWords{
    MoodWord{QLatin1StringView("party"), QLatin1StringView("party")},
    MoodWord{QLatin1StringView("romance"), QLatin1StringView("romance")},
    MoodWord{QLatin1StringView("romantic"), QLatin1StringView("romance")},
    MoodWord{QLatin1StringView("love"), QLatin1StringView("romance")},
    MoodWord{QLatin1StringView("workout"), QLatin1StringView("workout")},
    MoodWord{QLatin1StringView("focus"), QLatin1StringView("focus")},
    MoodWord{QLatin1StringView("study"), QLatin1StringView("focus")},
    MoodWord{QLatin1StringView("sleep"), QLatin1StringView("sleep")},
    MoodWord{QLatin1StringView("feel good"), QLatin1StringView("feel-good")},
    MoodWord{QLatin1StringView("happy"), QLatin1StringView("feel-good")},
    MoodWord{QLatin1StringView("sad"), QLatin1StringView("sad")},
    MoodWord{QLatin1StringView("energize"), QLatin1StringView("energize")},
    MoodWord{QLatin1StringView("energise"), QLatin1StringView("energize")},
    MoodWord{QLatin1StringView("energy"), QLatin1StringView("energize")},
    MoodWord{QLatin1StringView("commute"), QLatin1StringView("commute")},
    MoodWord{QLatin1StringView("gaming"), QLatin1StringView("gaming")},
    MoodWord{QLatin1StringView("monsoon"), QLatin1StringView("monsoon")},
};

struct Decade {
    int firstYear;
    QLatin1StringView object;
};
constexpr std::array kDecades{
    Decade{1950, QLatin1StringView("jukebox")},      Decade{1960, QLatin1StringView("transistor")},
    Decade{1970, QLatin1StringView("lava-lamp")},    Decade{1980, QLatin1StringView("arcade")},
    Decade{1990, QLatin1StringView("compact-disc")}, Decade{2000, QLatin1StringView("flip-phone")},
    Decade{2010, QLatin1StringView("smartphone")},   Decade{2020, QLatin1StringView("earbuds")},
};
constexpr int kFirstTwoDigitYear = 50;

// By the id of a podcast topic.
struct TopicObject {
    QLatin1StringView topic;
    QLatin1StringView object;
};
constexpr std::array kTopicObjects{
    TopicObject{QLatin1StringView("news"), QLatin1StringView("newspaper")},
    TopicObject{QLatin1StringView("comedy"), QLatin1StringView("jester-hat")},
    TopicObject{QLatin1StringView("true-crime"), QLatin1StringView("magnifier")},
    TopicObject{QLatin1StringView("history"), QLatin1StringView("marble-column")},
    TopicObject{QLatin1StringView("science"), QLatin1StringView("flask")},
    TopicObject{QLatin1StringView("technology"), QLatin1StringView("microchip")},
    TopicObject{QLatin1StringView("business"), QLatin1StringView("briefcase")},
    TopicObject{QLatin1StringView("sport"), QLatin1StringView("football")},
    TopicObject{QLatin1StringView("stories"), QLatin1StringView("open-book")},
    TopicObject{QLatin1StringView("society"), QLatin1StringView("speech-bubbles")},
    TopicObject{QLatin1StringView("health"), QLatin1StringView("fruit")},
    TopicObject{QLatin1StringView("education"), QLatin1StringView("graduation-cap")},
    TopicObject{QLatin1StringView("arts"), QLatin1StringView("palette")},
    TopicObject{QLatin1StringView("music"), QLatin1StringView("pop")},
    TopicObject{QLatin1StringView("film-and-tv"), QLatin1StringView("soundtrack")},
    TopicObject{QLatin1StringView("kids"), QLatin1StringView("kids")},
    TopicObject{QLatin1StringView("religion"), QLatin1StringView("candle")},
    TopicObject{QLatin1StringView("leisure"), QLatin1StringView("gaming")},
};

[[nodiscard]] QJsonObject readList()
{
    QFile file(QStringLiteral(":/placeholderart/artwork.json"));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

[[nodiscard]] QStringList namesIn(const QJsonValue& value)
{
    QStringList names;
    for (const QJsonValue& name : value.toArray()) {
        names.append(name.toString());
    }
    return names;
}

[[nodiscard]] QStringList ownNames(std::span<const QLatin1StringView> own)
{
    return QStringList(own.begin(), own.end());
}

[[nodiscard]] ArtworkList::GenreArt genreArtIn(const QJsonObject& genre)
{
    return {.cover = genre.value(QLatin1StringView("cover")).toString(),
            .object = genre.value(QLatin1StringView("tile")).toString()};
}

// Ready for hasWord, which finds whole words only: "trap" is not in "trapeze".
[[nodiscard]] QString asWords(const QString& normalisedName)
{
    return QLatin1Char(' ') + normalisedName + QLatin1Char(' ');
}

[[nodiscard]] bool hasWord(const QString& words, const QString& word)
{
    return words.contains(asWords(word));
}

[[nodiscard]] auto moodIn(const QString& normalisedName)
{
    return std::ranges::find_if(kMoodWords, [words = asWords(normalisedName)](const MoodWord& entry) {
        return hasWord(words, QString(entry.word));
    });
}

// "80" is 1980 and "10" is 2010; 0 without a number.
[[nodiscard]] int fullYear(const QString& digits)
{
    const int number = digits.toInt();
    if (digits.size() != 2) {
        return number;
    }
    return number + (number < kFirstTwoDigitYear ? 2000 : 1900);
}

} // namespace

const ArtworkList& ArtworkList::shared()
{
    static const ArtworkList list;
    return list;
}

ArtworkList::ArtworkList()
{
    const QJsonObject list = readList();
    for (const QJsonValue& coversOfGradient : list.value(QLatin1StringView("covers")).toArray()) {
        m_covers.append(namesIn(coversOfGradient));
    }
    m_artists = namesIn(list.value(QLatin1StringView("artists")));

    for (const QJsonValue& value : list.value(QLatin1StringView("genres")).toArray()) {
        const QJsonObject genre = value.toObject();
        m_genres.append({.words = namesIn(genre.value(QLatin1StringView("words"))), .art = genreArtIn(genre)});
    }
    m_unknownGenre = genreArtIn(list.value(QLatin1StringView("unknownGenre")).toObject());
    for (const Genre& genre : std::as_const(m_genres)) {
        if (!genre.art.cover.isEmpty()) {
            m_genreCovers.append(genre.art.cover);
        }
    }
    m_genreCovers.append(m_unknownGenre.cover);

    readCities(list.value(QLatin1StringView("cities")).toObject());
    const QJsonObject regionCharts = list.value(QLatin1StringView("regionCharts")).toObject();
    for (auto picture = regionCharts.constBegin(); picture != regionCharts.constEnd(); ++picture) {
        m_regionChartPictures.insert(picture.key(), picture.value().toString());
    }

    m_playlistCovers = namesIn(list.value(QLatin1StringView("mixes"))) + ownNames(kOwnMixCovers);
    m_spots = namesIn(list.value(QLatin1StringView("spots"))) + ownNames(kOwnSpots);
    m_accentLayers = namesIn(list.value(QLatin1StringView("accentLayers")));

    const QJsonObject objects = list.value(QLatin1StringView("tiles")).toObject();
    for (auto object = objects.constBegin(); object != objects.constEnd(); ++object) {
        const QJsonArray colours = object.value().toArray();
        m_objects.insert(object.key(), {.edge = QColor(colours.at(0).toString()), .middle = QColor(colours.at(1).toString())});
    }
    for (const OwnObject& object : kOwnObjects) {
        m_objects.insert(object.name, {.edge = QColor(object.edge), .middle = QColor(object.middle)});
    }
}

// Lower case without accents, "&" as "and" and every other sign as a space.
QString ArtworkList::normalised(QStringView name)
{
    return core::catalog::normalizeGenreName(name);
}

void ArtworkList::readCities(const QJsonObject& cities)
{
    for (auto city = cities.constBegin(); city != cities.constEnd(); ++city) {
        m_cityNames.append(city.key());
        m_cities.insert(normalised(city.key()), city.key());
        for (const QString& otherName : namesIn(city.value())) {
            m_cities.insert(normalised(otherName), city.key());
        }
    }
}

QString ArtworkList::coverFor(const QString& id) const
{
    // In the hue of the item's gradient, which also tints what is around the cover.
    const int coversPerGradient = static_cast<int>(m_covers.size()) / kGradientCount;
    const int gradient = core::ArtworkPlaceholder::gradientIndexForId(id, kGradientCount);
    const int cover = core::ArtworkPlaceholder::drawingIndexForId(id, kGradientCount, coversPerGradient);
    return m_covers.value(gradient * coversPerGradient + cover);
}

QString ArtworkList::artistFor(const QString& nameOrArtworkId) const
{
    const QStringView name = nameOrArtworkId.startsWith(kArtistPrefix)
        ? QStringView(nameOrArtworkId).sliced(kArtistPrefix.size())
        : QStringView(nameOrArtworkId);
    const int count = static_cast<int>(m_artists.size());
    return m_artists.value(
        core::ArtworkPlaceholder::drawingIndexForId(normalised(name), kGradientCount, count));
}

const ArtworkList::GenreArt& ArtworkList::genreFor(const QString& name) const
{
    const GenreArt* known = knownGenre(name);
    return known != nullptr ? *known : m_unknownGenre;
}

const ArtworkList::GenreArt* ArtworkList::knownGenre(const QString& name) const
{
    const QString words = asWords(normalised(name));
    const auto known = std::ranges::find_if(m_genres, [&words](const Genre& genre) {
        return std::ranges::any_of(genre.words, [&words](const QString& word) { return hasWord(words, word); });
    });
    return known != m_genres.cend() ? &known->art : nullptr;
}

QString ArtworkList::regionChartPicture(const QString& listed) const
{
    return m_regionChartPictures.value(listed, m_regionChartPictures.value(QStringLiteral("song")));
}

QString ArtworkList::moodObjectFor(const QString& name) const
{
    const auto mood = moodIn(normalised(name));
    return mood != kMoodWords.end() ? QString(mood->object) : genreFor(name).object;
}

bool ArtworkList::isMood(const QString& name) const
{
    if (moodIn(normalised(name)) != kMoodWords.end()) {
        return true;
    }
    // "Chill" is among the genres, because songs are given it as one.
    const GenreArt* genre = knownGenre(name);
    return genre == nullptr || genre->object == QLatin1StringView("chill");
}

QString ArtworkList::decadeObjectFor(const QString& name) const
{
    static const QRegularExpression digits(QStringLiteral("[0-9]+"));
    const int year = fullYear(digits.match(name).captured());
    const auto decade = std::ranges::find(kDecades, year - year % 10, &Decade::firstYear);
    return decade != kDecades.end() ? QString(decade->object) : m_unknownGenre.object;
}

QString ArtworkList::topicObjectFor(const QString& id) const
{
    const auto topic = std::ranges::find(kTopicObjects, id, &TopicObject::topic);
    return topic != kTopicObjects.end() ? QString(topic->object) : m_unknownGenre.object;
}

} // namespace lmp::ui
