#include "ui/broadcasts/CoverShades.h"

#include "core/playback/ArtworkAccent.h"
#include "ui/player/AmbientAccentSampler.h"

#include <QQmlEngine>
#include <QQuickAsyncImageProvider>
#include <QQuickTextureFactory>

#include <memory>
#include <optional>

namespace lmp::ui {

namespace {

constexpr QColor SlateMiddle(0x56, 0x61, 0x7a);
constexpr QColor SlateEdge(0x25, 0x2c, 0x3b);
// The brightness of a shade and the contrast it leaves white text.
constexpr double MiddleValue = 0.72;
constexpr double MiddleContrast = 4.5;
constexpr double EdgeValue = 0.36;
constexpr double EdgeContrast = 9.0;
constexpr QSize PictureSize(64, 64);

[[nodiscard]] QColor shadeOf(core::AccentRgb accent, double value, double contrast)
{
    const core::AccentRgb shade = core::ArtworkAccent::shadeUnderWhite(accent, value, contrast);
    return QColor(shade.red, shade.green, shade.blue);
}

// The id an image provider gets for an address, as an Image gives it.
[[nodiscard]] QString pictureId(const QUrl& source)
{
    return source.toString(QUrl::RemoveScheme | QUrl::RemoveAuthority).mid(1);
}

} // namespace

CoverShades::CoverShades(QObject* parent)
    : QObject(parent)
    , m_middle(SlateMiddle)
    , m_edge(SlateEdge)
{
}

CoverShades::~CoverShades()
{
    forgetRequest();
}

void CoverShades::setSource(const QUrl& source)
{
    if (source == m_source) {
        return;
    }
    m_source = source;
    emit sourceChanged();
    ask();
}

void CoverShades::ask()
{
    forgetRequest();
    const QQmlEngine* engine = qmlEngine(this);
    QQmlImageProviderBase* provider = engine != nullptr && m_source.scheme() == QLatin1StringView("image")
        ? engine->imageProvider(m_source.host())
        : nullptr;
    if (provider == nullptr || provider->imageType() != QQmlImageProviderBase::ImageResponse) {
        setShades(SlateMiddle, SlateEdge);
        return;
    }
    auto* pictures = static_cast<QQuickAsyncImageProvider*>(provider);
    m_request = pictures->requestImageResponse(pictureId(m_source), PictureSize);
    connect(m_request, &QQuickImageResponse::finished, m_request, &QObject::deleteLater);
    connect(m_request, &QQuickImageResponse::finished, this, &CoverShades::takePicture);
}

void CoverShades::forgetRequest()
{
    if (m_request) {
        disconnect(m_request, nullptr, this, nullptr);
        m_request->cancel();
        m_request.clear();
    }
}

void CoverShades::takePicture()
{
    if (!m_request) {
        return;
    }
    const std::unique_ptr<QQuickTextureFactory> picture(m_request->textureFactory());
    m_request.clear();
    const std::optional<core::AccentRgb> accent =
        picture ? AmbientAccentSampler::sampleImage(picture->image()) : std::nullopt;
    if (!accent) {
        setShades(SlateMiddle, SlateEdge);
        return;
    }
    setShades(shadeOf(*accent, MiddleValue, MiddleContrast), shadeOf(*accent, EdgeValue, EdgeContrast));
}

void CoverShades::setShades(const QColor& middle, const QColor& edge)
{
    if (middle == m_middle && edge == m_edge) {
        return;
    }
    m_middle = middle;
    m_edge = edge;
    emit shadesChanged();
}

} // namespace lmp::ui
