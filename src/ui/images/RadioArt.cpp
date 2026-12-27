#include "ui/images/RadioArt.h"

#include "core/model/ArtworkPlaceholder.h"
#include "core/playback/QueueTrackIdentity.h"

#include <algorithm>
#include <array>
#include <span>

namespace lmp::ui {

namespace {

using core::stations::Sound;

struct Radio {
    const char* name;
    QRgb edge;
    QRgb middle;
};

constexpr std::array kRadios{
    Radio{"pop", 0xFF0B6F8F, 0xFF4FD0E6},
    Radio{"rock", 0xFF1F3A8A, 0xFF6A94F5},
    Radio{"metal", 0xFF5C1016, 0xFFD0404A},
    Radio{"hip-hop", 0xFF4B1A8C, 0xFF9A5CF0},
    Radio{"electronic", 0xFF1B1464, 0xFF5A4BE0},
    Radio{"dance", 0xFF6A1FB0, 0xFFC070FF},
    Radio{"reggae", 0xFF0F5F96, 0xFF5CC0F0},
    Radio{"jazz", 0xFF7A2540, 0xFFE07A90},
    Radio{"classical", 0xFF0F5B56, 0xFF4CB8A8},
    Radio{"country", 0xFF14606E, 0xFF58B8C4},
    Radio{"latin", 0xFFA8480C, 0xFFFFB04A},
    Radio{"chill", 0xFF0A6F9D, 0xFF5FD0F0},
    Radio{"sleep", 0xFF232A6E, 0xFF6A78E8},
    Radio{"romance", 0xFF6A2A8C, 0xFFD890F0},
    Radio{"soul", 0xFF17555C, 0xFF58B8B4},
    Radio{"soundtrack", 0xFF8A3A10, 0xFFF2A35A},
    Radio{"golden-age", 0xFF1C5A48, 0xFF62BD98},
    Radio{"sixties", 0xFF0F6A80, 0xFF5ACCD8},
    Radio{"seventies", 0xFF0F5F66, 0xFF55B8B0},
    Radio{"eighties", 0xFF5A2AA8, 0xFFB08CFF},
    Radio{"nineties", 0xFF1A6A9C, 0xFF7AD0F5},
    Radio{"two-thousands", 0xFF3A2A9C, 0xFF8F80F5},
    Radio{"bollywood", 0xFF3A1C86, 0xFF8F6AF0},
    Radio{"dhol", 0xFF0F5F6A, 0xFF50B8B8},
    Radio{"clapperboard", 0xFFA33A0C, 0xFFFFA24A},
    Radio{"rickshaw", 0xFF7A1F6A, 0xFFE070C0},
    Radio{"old-hindi", 0xFF17555A, 0xFF58B0A8},
    Radio{"gramophone", 0xFF5A1F3A, 0xFFC86A8A},
    Radio{"harmonium", 0xFF1F3A8A, 0xFF6A90F0},
    Radio{"cassette", 0xFF0F5A7A, 0xFF50B0D0},
    Radio{"punjabi", 0xFFA3380C, 0xFFFF9A50},
    Radio{"south", 0xFF4A2A9C, 0xFF9A80F5},
    Radio{"filter-coffee", 0xFF0F5F4A, 0xFF4CC09A},
    Radio{"houseboat", 0xFF0F6A9C, 0xFF5CC4F0},
    Radio{"sweet-pot", 0xFF14606A, 0xFF58C0C0},
    Radio{"vada-pav", 0xFF5A2A9C, 0xFFA080F0},
    Radio{"kite", 0xFF0F5F4A, 0xFF50C09A},
    Radio{"tabla", 0xFF1A4A9C, 0xFF6A9CF0},
    Radio{"devotional", 0xFF1A5A9C, 0xFF70B8F2},
    Radio{"ghazal", 0xFF6A1F4A, 0xFFD0709C},
    Radio{"news", 0xFFA3281C, 0xFFFF8A6A},
    Radio{"megaphone", 0xFF1A3F9C, 0xFF6098F5},
    Radio{"talk", 0xFF1C4FB8, 0xFF6AA8FF},
    Radio{"sports", 0xFF1A6A35, 0xFF5FC878},
    Radio{"drama", 0xFF1A5560, 0xFF58B0B8},
    Radio{"kids", 0xFF0F6FA0, 0xFF66C8F5},
    Radio{"christmas", 0xFF14583A, 0xFF4CB880},
    Radio{"ice-lolly", 0xFF1A6FC0, 0xFF74BDF8},
    Radio{"fm-tower", 0xFF1A3F9C, 0xFF5F98F5},
    Radio{"headphones", 0xFF5A2A9C, 0xFFA888F8},
    Radio{"satellite", 0xFF3A2A9C, 0xFF8A7CF0},
    Radio{"microphone", 0xFF0F6A70, 0xFF52C0BC},
    Radio{"clock-radio", 0xFF1F5A70, 0xFF68B8CC},
    Radio{"balloon", 0xFF1A6FC0, 0xFF7AC8FF},
};

// After a radio's own: stations with the same radio still look different.
constexpr std::array kSharedColours{
    std::pair<QRgb, QRgb>{0xFF3A1C86, 0xFF8F6AF0}, std::pair<QRgb, QRgb>{0xFF0F5F66, 0xFF55B8B0},
    std::pair<QRgb, QRgb>{0xFFA8480C, 0xFFFFB04A}, std::pair<QRgb, QRgb>{0xFF1A4FA8, 0xFF70B0FF},
    std::pair<QRgb, QRgb>{0xFF1A6A35, 0xFF5FC878}, std::pair<QRgb, QRgb>{0xFF7A2540, 0xFFE07A90},
};

constexpr std::array kAnyStation{"fm-tower", "headphones", "satellite", "microphone", "clock-radio", "balloon"};

constexpr std::size_t kMostRadiosPerSound = 4;

struct SoundRadios {
    Sound sound;
    // The first stands for the sound itself; unused places are null.
    std::array<const char*, kMostRadiosPerSound> radios;
};

constexpr std::array kSoundRadios{
    SoundRadios{Sound::Christmas, {"christmas"}},
    SoundRadios{Sound::Devotional, {"devotional"}},
    SoundRadios{Sound::News, {"news", "megaphone"}},
    SoundRadios{Sound::Sports, {"sports"}},
    SoundRadios{Sound::Drama, {"drama"}},
    SoundRadios{Sound::Kids, {"kids"}},
    SoundRadios{Sound::Talk, {"talk"}},
    SoundRadios{Sound::Punjabi, {"punjabi"}},
    SoundRadios{Sound::Tamil, {"south", "filter-coffee"}},
    SoundRadios{Sound::Malayalam, {"houseboat"}},
    SoundRadios{Sound::Kannada, {"filter-coffee"}},
    SoundRadios{Sound::Telugu, {"south"}},
    SoundRadios{Sound::Bengali, {"sweet-pot"}},
    SoundRadios{Sound::Marathi, {"vada-pav"}},
    SoundRadios{Sound::Gujarati, {"kite"}},
    SoundRadios{Sound::IndianClassical, {"tabla"}},
    SoundRadios{Sound::Ghazal, {"ghazal"}},
    SoundRadios{Sound::OldHindi, {"old-hindi", "gramophone", "harmonium", "cassette"}},
    SoundRadios{Sound::Bollywood, {"bollywood", "dhol", "clapperboard", "rickshaw"}},
    SoundRadios{Sound::TwoThousands, {"two-thousands"}},
    SoundRadios{Sound::Nineties, {"nineties"}},
    SoundRadios{Sound::Eighties, {"eighties"}},
    SoundRadios{Sound::Seventies, {"seventies"}},
    SoundRadios{Sound::Sixties, {"sixties"}},
    SoundRadios{Sound::Reggae, {"reggae"}},
    SoundRadios{Sound::Metal, {"metal"}},
    SoundRadios{Sound::HipHop, {"hip-hop"}},
    SoundRadios{Sound::Jazz, {"jazz"}},
    SoundRadios{Sound::Classical, {"classical"}},
    SoundRadios{Sound::Country, {"country"}},
    SoundRadios{Sound::Latin, {"latin"}},
    SoundRadios{Sound::Sleep, {"sleep"}},
    SoundRadios{Sound::Chill, {"chill"}},
    SoundRadios{Sound::LoveSongs, {"romance"}},
    SoundRadios{Sound::Oldies, {"golden-age"}},
    SoundRadios{Sound::Soul, {"soul"}},
    SoundRadios{Sound::Soundtracks, {"soundtrack"}},
    SoundRadios{Sound::Dance, {"dance"}},
    SoundRadios{Sound::Electronic, {"electronic"}},
    SoundRadios{Sound::Rock, {"rock"}},
    SoundRadios{Sound::Pop, {"pop", "ice-lolly"}},
};

// Where a sound has few radios of its own, one station in this many gets another one.
constexpr int kGuestEvery = 3;
constexpr std::size_t kFewRadios = 2;

constexpr QLatin1StringView kFolder{"radios"};

[[nodiscard]] std::span<const char* const> radiosFor(Sound sound)
{
    const auto entry = std::ranges::find(kSoundRadios, sound, &SoundRadios::sound);
    if (entry == kSoundRadios.end()) {
        return kAnyStation;
    }
    const auto end = std::ranges::find(entry->radios, nullptr);
    return {entry->radios.begin(), end};
}

[[nodiscard]] const Radio* radioNamed(const QString& name)
{
    const auto radio = std::ranges::find_if(
        kRadios, [&name](const Radio& candidate) { return name == QLatin1StringView(candidate.name); });
    return radio == kRadios.end() ? nullptr : &*radio;
}

} // namespace

QStringList radioNames()
{
    QStringList names;
    for (const Radio& radio : kRadios) {
        names.append(QString::fromLatin1(radio.name));
    }
    return names;
}

int radioColourCount()
{
    return 1 + static_cast<int>(kSharedColours.size());
}

RadioLook radioLookOf(const core::Track& station)
{
    using core::ArtworkPlaceholder;
    std::span<const char* const> radios = radiosFor(core::stations::soundOf(station.title, station.artist));
    const bool isGuest = ArtworkPlaceholder::gradientIndexForId(station.title, kGuestEvery) == 0;
    if (radios.size() <= kFewRadios && isGuest) {
        radios = kAnyStation;
    }

    // Each choice takes what the one before leaves of the name's hash.
    const int count = static_cast<int>(radios.size());
    const int radio = ArtworkPlaceholder::drawingIndexForId(station.title, kGuestEvery, count);
    const int colours = ArtworkPlaceholder::drawingIndexForId(station.title, kGuestEvery * count, radioColourCount());
    return {QString::fromLatin1(radios[static_cast<std::size_t>(radio)]), colours};
}

RadioLook radioLookOf(Sound sound)
{
    return {QString::fromLatin1(radiosFor(sound).front()), 0};
}

RadioColours radioColoursOf(const RadioLook& look)
{
    if (look.colours > 0 && look.colours < radioColourCount()) {
        const auto& [edge, middle] = kSharedColours.at(static_cast<std::size_t>(look.colours - 1));
        return {QColor(edge), QColor(middle)};
    }
    const Radio* radio = radioNamed(look.radio);
    return radio == nullptr ? RadioColours{} : RadioColours{QColor(radio->edge), QColor(radio->middle)};
}

QString radioPictureId(const RadioLook& look)
{
    return QStringLiteral("%1/%2/%3").arg(kFolder, look.radio, QString::number(look.colours));
}

QString stationArtworkId(const core::Track& station)
{
    return radioPictureId(radioLookOf(station)) + QLatin1Char('/') + core::queueTrackIdentity(station);
}

std::optional<RadioLook> radioLookIn(const QString& id)
{
    const QString radio = id.section(QLatin1Char('/'), 1, 1);
    bool isNumber = false;
    const int colours = id.section(QLatin1Char('/'), 2, 2).toInt(&isNumber);
    const bool isKnown = id.section(QLatin1Char('/'), 0, 0) == kFolder && radioNamed(radio) != nullptr;
    if (!isKnown || !isNumber || colours < 0 || colours >= radioColourCount()) {
        return std::nullopt;
    }
    return RadioLook{radio, colours};
}

} // namespace lmp::ui
