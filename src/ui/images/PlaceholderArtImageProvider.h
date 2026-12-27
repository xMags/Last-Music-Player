#pragma once

#include <QByteArray>
#include <QImage>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>
#include <QStringList>

namespace lmp::ui {

// The square drawings shown for a missing picture, kept as resources below
// ":/placeholderart". An unknown one gives an empty image.
//
// "image://placeholder/covers/<name>" is a finished cover in its own colours.
// "image://placeholder/<person>/<gradient>" is a template for a person, whose
// colour placeholders take tones of that entry of artworkGradients().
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

    [[nodiscard]] static const QStringList& coverNames();
    [[nodiscard]] static const QStringList& personDrawings();

    // The drawing behind an image id; empty when it is unknown.
    [[nodiscard]] static QByteArray svgFor(const QString& id);

private:
    [[nodiscard]] static QByteArray personSvg(const QString& drawing, int gradientIndex);
};

} // namespace lmp::ui
