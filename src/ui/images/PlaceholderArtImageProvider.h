#pragma once

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QLatin1StringView>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>

#include "core/catalog/CatalogModels.h"

namespace lmp::ui {

// The square drawings shown for a missing picture, kept as resources below
// ":/placeholderart". An unknown one gives an empty image. Only the flat covers are in
// this repository: a build without the other pictures shows a cover for each of them.
//
// "image://placeholder/covers/<name>" is a finished cover in its own colours.
// "image://placeholder/artists/<name>" is the portrait of an artist without a photo,
// "image://placeholder/genres/<name>" the cover of a genre and
// "image://placeholder/objects/<name>" an object on a glow, for a genre without a cover.
// In "raised-objects" the object leaves room for a name under it, and "tiles" and
// "narrow-tiles" are the end of a browse tile, 210 or 130 wide and 104 high, and "bands"
// that of the band on a topic's page, up to 580 wide and 168 high. "pages" is the square
// picture at the top of a genre's or a decade's page.
// "image://placeholder/cities/<name>" is the picture of a city's chart and
// "image://placeholder/mixes/<name>" the cover of a generated mix or a built-in playlist.
// "image://placeholder/countries/<code>" is the picture of a country (CountryPictures).
// ArtworkList says which item gets which.
// "image://placeholder/spots/<name>" is a picture made for one place, and
// "image://placeholder/accents/<name>/<rrggbb>" one in the accent colour.
// "image://placeholder/radios/<radio>/<colours>" is a radio station's (RadioArt), and
// "image://placeholder/radio/<radio>" the same radio with nothing behind it.
// "image://placeholder/cut-outs/<name>" the same for an object; see-through in a build without it.
//
// Thread safety: requestImage may run on QML's loader threads; it reads only
// resources, constant tables and its arguments.
class PlaceholderArtImageProvider final : public QQuickImageProvider {
public:
    static constexpr QLatin1StringView ProviderId{"placeholder"};

    PlaceholderArtImageProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    // The image source for an item without a picture: a portrait for an artist
    // (`person`), the radio a station's id names, a cover for anything else. The
    // same id always gets the same one.
    [[nodiscard]] static QString sourceFor(const QString& artworkId, bool person);

    // The colour of a browse tile, away from its picture (CollectionCardModel::Card::tileObject).
    [[nodiscard]] static QColor tileColour(const QString& tileObject);
    // The picture of the page behind a browse tile, and the colour that page has a hint of.
    [[nodiscard]] static QString pageSource(const QString& tileObject);
    [[nodiscard]] static QColor pageColour(const QString& tileObject);
    // A radio with nothing behind it.
    [[nodiscard]] static QString radioSource(const QString& radio);
    // An object with nothing behind it.
    [[nodiscard]] static QString cutOutSource(const QString& object);
    // The image source for a genre's picture, by the genre's name as it is stored.
    [[nodiscard]] static QString genreSource(const QString& genre);

    // The image source for a generated mix or a built-in playlist, by its cover's name.
    [[nodiscard]] static QString playlistSource(const QString& cover);

    // The image source for a country by its two-letter code; any city for one without a picture.
    [[nodiscard]] static QString countrySource(const QString& code);

    // The image source for a picture in the accent colour.
    [[nodiscard]] static QString accentSource(QLatin1StringView name, const QColor& accent);

    enum class ChartPlace {
        // With the chart's name written over the picture.
        Card,
        Page,
    };
    // The image source for a chart.
    [[nodiscard]] static QString chartSource(const core::catalog::ChartDescriptor& chart, ChartPlace place);

    // The drawing behind an image id that names a cover; empty when it is unknown.
    [[nodiscard]] static QByteArray svgFor(const QString& id);

private:
    [[nodiscard]] static QImage draw(const QString& id, const QSize& size);
};

} // namespace lmp::ui
