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
// "image://placeholder/radios/<radio>/<colours>" is a radio station's (RadioArt), and
// "image://placeholder/radio/<radio>" the same radio with nothing behind it.
//
// Thread safety: requestImage may run on QML's loader threads; it reads only
// resources, constant tables and its arguments.
class PlaceholderArtImageProvider final : public QQuickImageProvider {
public:
    static constexpr QLatin1StringView ProviderId{"placeholder"};

    PlaceholderArtImageProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    // The image source for an item without a picture: a person for an artist,
    // the radio a station's id names, a cover design for anything else. The
    // same id always gets the same one.
    [[nodiscard]] static QString sourceFor(const QString& artworkId, bool person);

    // A radio with nothing behind it.
    [[nodiscard]] static QString radioSource(const QString& radio);

    [[nodiscard]] static const QStringList& coverNames();
    [[nodiscard]] static const QStringList& personDrawings();

    // The drawing behind an image id that names a cover or a person; empty
    // when it is unknown.
    [[nodiscard]] static QByteArray svgFor(const QString& id);

private:
    [[nodiscard]] static QImage draw(const QString& id, const QSize& size);
    [[nodiscard]] static QByteArray personSvg(const QString& drawing, int gradientIndex);
};

} // namespace lmp::ui
