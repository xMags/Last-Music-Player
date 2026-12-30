#include "ui/home/SilkLook.h"

#include <QLatin1StringView>
#include <QRgb>

#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace lmp::ui {

namespace {

struct CoverSilk {
    QLatin1StringView cover;
    QRgb deep;
    QRgb body;
    QRgb warm;
    QRgb light;
};

// Neighbours on Home differ in colour: the daily mixes stand in this order.
constexpr CoverSilk kSilks[] = {
    {QLatin1StringView("daily-1"), 0xff3a0524, 0xffb3123f, 0xffff6a2b, 0xffffd27a},
    {QLatin1StringView("daily-2"), 0xff1c0b52, 0xff6a35e8, 0xfff269c4, 0xffffd3dc},
    {QLatin1StringView("daily-3"), 0xff04202f, 0xff0b6474, 0xffe79a4b, 0xffffe9bd},
    {QLatin1StringView("daily-4"), 0xff032b2a, 0xff078a68, 0xff7bdc7a, 0xfff7f7b0},
    {QLatin1StringView("daily-5"), 0xff050a2e, 0xff1440e0, 0xff23b8ff, 0xffd6f4ff},
    {QLatin1StringView("on-repeat"), 0xff2e0440, 0xffa3129a, 0xffff5a8a, 0xffffd0a8},
    {QLatin1StringView("discover-weekly"), 0xff0b1a4a, 0xff2a5bd7, 0xff9a8bff, 0xffffe0f2},
    {QLatin1StringView("time-capsule"), 0xff2a1206, 0xff9c4a16, 0xffe8a13c, 0xffffedc0},
    {QLatin1StringView("fresh-finds"), 0xff03301f, 0xff12a05c, 0xffb8e04a, 0xfffffbc4},
    {QLatin1StringView("discovery-mix"), 0xff0a0838, 0xff4a1fc4, 0xffff5fa8, 0xffffc98a},
    {QLatin1StringView("braid"), 0xff062a3a, 0xff0c7fa8, 0xff5fd0d8, 0xfff4f0d0},
    {QLatin1StringView("knot"), 0xff3a0a0a, 0xffc93a1e, 0xffffa84a, 0xfffff0c8},
    {QLatin1StringView("rings"), 0xff1a0a3c, 0xff6d2fb8, 0xffc98af5, 0xffffe6f5},
    {QLatin1StringView("twist"), 0xff06281c, 0xff0f7a5a, 0xffe8b84a, 0xfffff3cc},
};

// The mixes' silk is worn a little dimmer than it is dyed, its bright folds most, so a row
// of them stays calm beside the covers.
constexpr double kDimmedSaturation = 0.92;
constexpr double kDimmedBody = 0.88;
constexpr double kDimmedWarm = 0.78;
constexpr double kDimmedLight = 0.74;

[[nodiscard]] QColor dimmed(QRgb dye, double brightness)
{
    const QColor color = QColor::fromRgb(dye);
    return QColor::fromHsvF(color.hsvHueF(), color.hsvSaturationF() * kDimmedSaturation, color.valueF() * brightness)
        .toRgb();
}

// Silk in a cover's colour: how bright each shade is, the contrast that leaves white words,
// and how far its hue leans away from the cover's, so the folds are not all of one colour.
struct Dye {
    double value;
    double contrast;
    int hueShift;
};
constexpr Dye kDeepDye{0.16, 14.0, -18};
constexpr Dye kBodyDye{0.44, 8.0, 0};
constexpr Dye kWarmDye{0.70, 5.4, 18};
constexpr Dye kLightDye{0.86, 4.5, 32};
// Yellow darkened under white words is olive: orange and brown lean to red instead.
constexpr int kFirstOrangeHue = 8;
constexpr int kLastOrangeHue = 70;

[[nodiscard]] QColor dyed(core::AccentRgb accent, const Dye& dye)
{
    QColor leaning = QColor(accent.red, accent.green, accent.blue).toHsv();
    // A grey has no hue to lean from.
    if (const int hue = leaning.hsvHue(); hue >= 0) {
        const bool isOrange = hue >= kFirstOrangeHue && hue <= kLastOrangeHue;
        const int shift = isOrange ? -std::abs(dye.hueShift) : dye.hueShift;
        leaning.setHsv((hue + shift + 360) % 360, leaning.hsvSaturation(), leaning.value());
    }
    const core::AccentRgb shade = core::ArtworkAccent::shadeUnderWhite(
        {leaning.red(), leaning.green(), leaning.blue()}, dye.value, dye.contrast);
    return QColor(shade.red, shade.green, shade.blue);
}

constexpr double kFirstSeed = 0.6;
constexpr double kSeedStep = 1.37;

} // namespace

SilkLook SilkLook::forCover(const QString& cover)
{
    const auto* found = std::ranges::find(kSilks, cover, &CoverSilk::cover);
    if (found == std::end(kSilks)) {
        found = std::begin(kSilks);
    }

    SilkLook look;
    look.deep = QColor::fromRgb(found->deep);
    look.body = dimmed(found->body, kDimmedBody);
    look.warm = dimmed(found->warm, kDimmedWarm);
    look.light = dimmed(found->light, kDimmedLight);
    look.seed = kFirstSeed + kSeedStep * static_cast<double>(std::distance(std::begin(kSilks), found));
    return look;
}

SilkLook SilkLook::inColour(core::AccentRgb accent)
{
    SilkLook look;
    look.deep = dyed(accent, kDeepDye);
    look.body = dyed(accent, kBodyDye);
    look.warm = dyed(accent, kWarmDye);
    look.light = dyed(accent, kLightDye);
    look.seed = kFirstSeed;
    return look;
}

} // namespace lmp::ui
