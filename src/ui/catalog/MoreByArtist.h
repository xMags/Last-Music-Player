#pragma once

#include "core/async/Result.h"
#include "core/catalog/ArtistPageLoader.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"
#include "ui/catalog/CatalogCardModel.h"

#include <QFuture>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

namespace lmp::core {
namespace addon {
class AddonPages;
}
namespace catalog {
class CatalogService;
}
namespace melometa {
class MelometaPages;
}
} // namespace lmp::core

namespace lmp::ui {

class Navigator;

// The other albums of an album's artist, for the row under its songs. The pages of online
// and of saved albums share one: only one of them is on screen at a time.
//
// The artist is asked for where the album's songs come from, as "Go to artist" does. The
// row stays empty for an album of several artists, for one of files on this PC, and when
// nothing is found: it is an extra, so a failure is not shown.
//
// GUI thread only.
class MoreByArtist final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the album pages")

    // "More by Example Artist".
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::CatalogCardModel* albums READ albums CONSTANT FINAL)

public:
    static constexpr qsizetype AlbumLimit = 20;

    struct Album {
        QString title;
        QString artist;
        QList<core::Track> songs;
    };

    struct Parts {
        core::catalog::CatalogService& catalog;
        Navigator& navigator;
        // Whether pages of online artists open at all now.
        std::function<bool()> opensArtists;
        // Whether the catalogue service answers; else only addons do.
        std::function<bool()> usesCatalogue;
        core::melometa::MelometaPages* melometa = nullptr;
        core::addon::AddonPages* addonPages = nullptr;
    };

    // Everything in `parts` outlives this object.
    explicit MoreByArtist(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString title() const;
    [[nodiscard]] CatalogCardModel* albums() { return &m_albums; }

    // Looks for the others beside `album`; the row fills when they are found.
    void showBeside(const Album& album);
    void clear();

    Q_INVOKABLE void openAlbum(int row);
    // All of the artist's albums.
    Q_INVOKABLE void openAll();

signals:
    void changed();

private:
    using Found = core::Result<core::catalog::ArtistPageResult>;

    [[nodiscard]] QFuture<Found> artistPage(const core::catalog::ArtistPageTarget& target);
    void show(const core::catalog::ArtistPageResult& artist, const QString& besideTitle);

    Parts m_parts;
    core::catalog::ArtistPageLoader m_loader;
    std::uint64_t m_request = 0;
    QString m_artistName;
    core::catalog::ArtistPageTarget m_artist;
    // Which of the artist's sections the albums are from: its id and its title.
    QString m_sectionId;
    QString m_sectionTitle;
    CatalogCardModel m_albums;
};

} // namespace lmp::ui
