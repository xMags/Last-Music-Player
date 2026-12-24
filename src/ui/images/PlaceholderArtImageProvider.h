#pragma once

#include <QByteArray>
#include <QImage>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>
#include <QStringList>

namespace lmp::ui {

// The drawings shown for a missing picture: "image://placeholder/<drawing>/<gradient>",
// where the gradient is an index into artworkGradients(). The drawings are
// square templates kept as resources (":/placeholderart/<drawing>.svg") whose
// colour placeholders take tones of that gradient. Tiles with the same
// drawing, gradient and size share one picture. An unknown drawing or
// gradient gives an empty image.
//
// Thread safety: requestImage may run on QML's loader threads; it reads only
// resources, constant tables and its arguments.
class PlaceholderArtImageProvider final : public QQuickImageProvider {
public:
    static constexpr QLatin1StringView ProviderId{"placeholder"};

    PlaceholderArtImageProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    // The image source for an item without a picture: a person for an artist,
    // a cover design for anything else. The same id always gets the same one.
    [[nodiscard]] static QString sourceFor(const QString& artworkId, bool person);

    [[nodiscard]] static const QStringList& coverDrawings();
    [[nodiscard]] static const QStringList& personDrawings();

    // The template with the gradient's tones put in; empty when either is unknown.
    [[nodiscard]] static QByteArray svgFor(const QString& drawing, int gradientIndex);
};

} // namespace lmp::ui
