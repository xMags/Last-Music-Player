#include "ui/broadcasts/CoverShades.h"

#include "core/playback/ArtworkAccent.h"
#include "ui/images/PictureRim.h"
#include "ui/player/AmbientAccentSampler.h"

#include <QImageReader>
#include <QQmlEngine>
#include <QQuickAsyncImageProvider>
#include <QQuickImageProvider>
#include <QQuickTextureFactory>
#include <QtConcurrent/QtConcurrentRun>

#include <memory>
#include <optional>
#include <utility>

namespace lmp::ui {

namespace {

constexpr QColor SlateMiddle(0x56, 0x61, 0x7a);
constexpr QColor SlateEdge(0x25, 0x2c, 0x3b);
constexpr core::AccentRgb SlateAccent{0x56, 0x61, 0x7a};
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

[[nodiscard]] QImage readFile(const QString& path)
{
    QImageReader reader(path);
    reader.setScaledSize(PictureSize);
    return reader.read();
}

} // namespace

CoverShades::CoverShades(QObject* parent)
    : QObject(parent)
    , m_middle(SlateMiddle)
    , m_edge(SlateEdge)
    , m_silk(SilkLook::inColour(SlateAccent))
{
    m_pool.setMaxThreadCount(1);
}

CoverShades::~CoverShades()
{
    forgetRequest();
    m_pool.clear();
    m_pool.waitForDone();
}

void CoverShades::setSource(const QUrl& source)
{
    if (source == m_source) {
        return;
    }
    m_source = source;
    emit sourceChanged();
    askAgain();
}

void CoverShades::setStandIn(const QUrl& standIn)
{
    if (standIn == m_standIn) {
        return;
    }
    const bool isNeeded = m_asked != m_source || m_source.isEmpty() || m_isMissing;
    m_standIn = standIn;
    emit standInChanged();
    if (isNeeded) {
        askAgain();
    }
}

void CoverShades::askAgain()
{
    ask(m_source.isEmpty() ? m_standIn : m_source);
}

void CoverShades::ask(const QUrl& address)
{
    forgetRequest();
    m_asked = address;
    m_isMissing = false;
    if (address.isLocalFile()) {
        sampleInBackground([path = address.toLocalFile()]() { return readFile(path); });
        return;
    }
    const QQmlEngine* engine = qmlEngine(this);
    QQmlImageProviderBase* provider = engine != nullptr && address.scheme() == QLatin1StringView("image")
        ? engine->imageProvider(address.host())
        : nullptr;
    if (provider != nullptr && provider->imageType() == QQmlImageProviderBase::Image) {
        auto* pictures = static_cast<QQuickImageProvider*>(provider);
        sampleInBackground([pictures, id = pictureId(address)]() {
            QSize size;
            return pictures->requestImage(id, &size, PictureSize);
        });
        return;
    }
    if (provider == nullptr || provider->imageType() != QQmlImageProviderBase::ImageResponse) {
        take({});
        return;
    }
    auto* pictures = static_cast<QQuickAsyncImageProvider*>(provider);
    m_request = pictures->requestImageResponse(pictureId(address), PictureSize);
    connect(m_request, &QQuickImageResponse::finished, m_request, &QObject::deleteLater);
    connect(m_request, &QQuickImageResponse::finished, this, &CoverShades::takePicture);
}

void CoverShades::sampleInBackground(std::function<QImage()> readPicture)
{
    const core::RequestScope::Token token = m_requests.next();
    QtConcurrent::run(&m_pool, [readPicture = std::move(readPicture)]() {
        return sampleOf(readPicture());
    }).then(this, [this, token](const Sample& sample) {
        if (m_requests.isCurrent(token)) {
            take(sample);
        }
    });
}

void CoverShades::forgetRequest()
{
    m_requests.invalidate();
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
    take(sampleOf(picture ? picture->image() : QImage()));
}

CoverShades::Sample CoverShades::sampleOf(const QImage& picture)
{
    return {.loaded = !picture.isNull(),
            .accent = AmbientAccentSampler::sampleImage(picture),
            .rim = pictureRimColour(picture)};
}

void CoverShades::take(const Sample& sample)
{
    const bool canStandIn = !m_standIn.isEmpty() && m_asked != m_standIn;
    if (!sample.loaded && canStandIn) {
        ask(m_standIn);
        return;
    }
    m_isMissing = !sample.loaded;
    setAccent(sample.accent);
    setRim(sample.rim);
}

void CoverShades::setRim(const QColor& rim)
{
    if (rim == m_rim) {
        return;
    }
    m_rim = rim;
    emit rimChanged();
}

void CoverShades::setAccent(const std::optional<core::AccentRgb>& accent)
{
    if (!accent) {
        setSlate();
        return;
    }
    setShades(shadeOf(*accent, MiddleValue, MiddleContrast), shadeOf(*accent, EdgeValue, EdgeContrast),
              SilkLook::inColour(*accent));
}

void CoverShades::setSlate()
{
    setShades(SlateMiddle, SlateEdge, SilkLook::inColour(SlateAccent));
}

void CoverShades::setShades(const QColor& middle, const QColor& edge, const SilkLook& silk)
{
    if (middle == m_middle && edge == m_edge && silk == m_silk) {
        return;
    }
    m_middle = middle;
    m_edge = edge;
    m_silk = silk;
    emit shadesChanged();
}

} // namespace lmp::ui
