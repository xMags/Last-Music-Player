#include "ui/theme/PageLook.h"

#include "ui/theme/ColorMix.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lmp::ui {

namespace {

constexpr QColor White(255, 255, 255);
constexpr QColor Black(0, 0, 0);
// What a dark page's colour gives way to, and how far.
constexpr QColor Night(22, 22, 24);
constexpr double NightShare = 0.87;
// How light every light page is, whatever its picture.
constexpr double LightPageLuminance = 0.89;
constexpr double DarkPictureLuminance = 0.38;
// A darker picture is lifted first: black has no colour to give.
constexpr double LeastBrightness = 41.0 / 255.0;
constexpr double QuietContrast = 4.6;

[[nodiscard]] double linear(double channel)
{
    return channel <= 0.04045 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
}

[[nodiscard]] double luminance(const QColor& colour)
{
    return 0.2126 * linear(colour.redF()) + 0.7152 * linear(colour.greenF()) + 0.0722 * linear(colour.blueF());
}

[[nodiscard]] double contrast(const QColor& one, const QColor& other)
{
    const auto [dark, light] = std::minmax({luminance(one), luminance(other)});
    return (light + 0.05) / (dark + 0.05);
}

[[nodiscard]] double brightestChannel(const QColor& colour)
{
    return std::max({colour.redF(), colour.greenF(), colour.blueF()});
}

[[nodiscard]] QColor scaled(const QColor& colour, double factor)
{
    const auto channel = [factor](float value) { return static_cast<float>(std::min(1.0, value * factor)); };
    return QColor::fromRgbF(channel(colour.redF()), channel(colour.greenF()), channel(colour.blueF()));
}

[[nodiscard]] QColor translucent(QColor colour, double alpha)
{
    colour.setAlphaF(static_cast<float>(alpha));
    return colour;
}

// `colour`, darkened until white text has the contrast it needs.
[[nodiscard]] QColor darkenedUnderWhite(const QColor& colour, double neededContrast)
{
    constexpr int Steps = 50;
    for (int step = Steps; step > 0; --step) {
        const QColor shade = scaled(colour, static_cast<double>(step) / Steps);
        if (contrast(shade, White) >= neededContrast) {
            return shade;
        }
    }
    return Black;
}

[[nodiscard]] QColor lightenedTo(double brightness, const QColor& colour)
{
    constexpr int Steps = 100;
    for (int step = 0; step < Steps; ++step) {
        const QColor shade = mixSrgb(White, colour, static_cast<double>(step) / Steps);
        if (luminance(shade) >= brightness) {
            return shade;
        }
    }
    return White;
}

// `text` moved up to `most` of the way to `towards`, as far as it stays easy to read.
[[nodiscard]] QColor quietest(const QColor& text, const QColor& towards, const QColor& ground, double most)
{
    constexpr double Step = 0.02;
    for (double share = most; share > 0; share -= Step) {
        const QColor shade = mixSrgb(towards, text, share);
        if (contrast(shade, ground) >= QuietContrast) {
            return shade;
        }
    }
    return text;
}

[[nodiscard]] QColor darkGround(const QColor& cover)
{
    const double brightest = brightestChannel(cover);
    const QColor lifted = brightest >= LeastBrightness
        ? cover
        : mixSrgb(White, cover, (LeastBrightness - brightest) / (1 - brightest));
    const double neededContrast = luminance(cover) > DarkPictureLuminance ? 9.0 : 5.4;
    return mixSrgb(Night, darkenedUnderWhite(lifted, neededContrast), NightShare);
}

[[nodiscard]] QColor groundFor(const QColor& cover, bool isDark)
{
    return isDark ? darkGround(cover) : lightenedTo(LightPageLuminance, cover);
}

[[nodiscard]] PageLook darkLook(const QColor& ground)
{
    const QColor glow = scaled(ground, 1.0 / std::max(brightestChannel(ground), 1.0 / 255.0));
    const QColor tint = mixSrgb(glow, White, 0.35);

    PageLook look;
    look.ground = ground;
    look.deep = scaled(ground, 0.74);
    look.text = White;
    look.quiet = quietest(White, mixSrgb(ground, tint, 0.12), ground, 1);
    look.line = mixSrgb(White, ground, 0.18);
    look.button = translucent(White, 0.13);
    look.glass = translucent(scaled(ground, 0.58), 0.88);
    look.glassEdge = translucent(White, 0.14);
    return look;
}

[[nodiscard]] PageLook lightLook(const QColor& ground)
{
    PageLook look;
    look.ground = ground;
    look.deep = ground;
    look.text = Black;
    look.quiet = quietest(Black, ground, ground, 0.5);
    look.line = mixSrgb(Black, ground, 0.16);
    look.button = translucent(Black, 0.08);
    look.glass = translucent(mixSrgb(White, ground, 0.6), 0.88);
    look.glassEdge = translucent(Black, 0.08);
    return look;
}

} // namespace

PageLook PageLook::of(const QColor& cover, const QColor& plainGround, bool isDark)
{
    const bool hasCover = cover.isValid() && cover.alpha() > 0;
    const QColor ground = hasCover ? groundFor(cover, isDark) : plainGround;
    PageLook look = isDark ? darkLook(ground) : lightLook(ground);
    look.farButton = mixSrgb(look.text, ground, 0.14);
    look.buttonHover = translucent(look.text, 0.22);
    look.rowHover = translucent(look.text, 0.09);
    look.hasDarkPicture = hasCover && luminance(cover) < DarkPictureLuminance;
    return look;
}

} // namespace lmp::ui
