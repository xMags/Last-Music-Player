#include "ui/addons/AddonCardColours.h"

#include "ui/images/ArtworkImageProvider.h"
#include "ui/player/AmbientAccentSampler.h"

#include <QImage>
#include <QSize>

#include <optional>
#include <utility>

namespace lmp::ui {

namespace {

constexpr QColor PlainColour(0x20, 0x2B, 0x4D);
constexpr float CardSaturation = 0.6F;
constexpr float CardLightness = 0.16F;
// Plenty to find a colour in.
constexpr QSize SampleFit(128, 128);

} // namespace

AddonCardColours::AddonCardColours(FetchPicture fetch, QObject* parent)
    : QObject(parent)
    , m_fetch(std::move(fetch))
{
}

QColor AddonCardColours::colourFor(const QString& logoUrl) const
{
    return m_colours.value(logoUrl, PlainColour);
}

void AddonCardColours::lookAt(const QString& logoUrl)
{
    if (logoUrl.isEmpty() || m_colours.contains(logoUrl)) {
        return;
    }
    m_colours.insert(logoUrl, PlainColour);
    m_fetch(logoUrl)
        .then(QtFuture::Launch::Async,
              [](const core::Result<QByteArray>& logo) -> std::optional<QColor> {
                  return logo ? std::optional(cardColour(logo.value())) : std::nullopt;
              })
        .then(this, [this, logoUrl](const std::optional<QColor>& colour) {
            if (!colour) {
                // The addon may be back the next time.
                m_colours.remove(logoUrl);
                return;
            }
            m_colours.insert(logoUrl, *colour);
            emit changed();
        });
}

QColor AddonCardColours::cardColour(const QByteArray& logo)
{
    const QImage picture = ArtworkImageProvider::decode(logo, SampleFit);
    const std::optional<core::AccentRgb> strongest = AmbientAccentSampler::sampleImage(picture);
    if (!strongest) {
        return PlainColour;
    }
    const QColor colour(strongest->red, strongest->green, strongest->blue);
    return QColor::fromHslF(colour.hslHueF(), CardSaturation, CardLightness);
}

} // namespace lmp::ui
