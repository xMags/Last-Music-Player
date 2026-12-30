#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/model/Track.h"
#include "ui/catalog/CatalogCardModel.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

namespace lmp::core::catalog {
class CatalogService;
}

namespace lmp::ui {

class Navigator;

// Albums like the one on screen, for the row at the end of its page. The pages of online and
// of saved albums share one: only one of them is on screen at a time.
//
// Only the account's catalogue knows them. The row stays empty for an album from elsewhere,
// for one of files on this PC, and when nothing is found: it is an extra, so a failure is not
// shown.
//
// GUI thread only.
class MoreLikeThis final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the album pages")

    Q_PROPERTY(lmp::ui::CatalogCardModel* albums READ albums CONSTANT FINAL)

public:
    static constexpr qsizetype AlbumLimit = 20;

    struct Album {
        // What names it to the catalogue: its id there, or its title alone.
        core::account::LibraryArtistIdentity identity;
        QString artist;
        QList<core::Track> songs;
    };

    struct Parts {
        core::catalog::CatalogService& catalog;
        Navigator& navigator;
        // Whether the catalogue service answers now.
        std::function<bool()> usesCatalogue;
    };

    // Everything in `parts` outlives this object.
    explicit MoreLikeThis(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] CatalogCardModel* albums() { return &m_albums; }

    // Looks for albums like `album`; the row fills when they are found.
    void showBeside(const Album& album);
    void clear();

    Q_INVOKABLE void openAlbum(int row);

private:
    [[nodiscard]] bool isFromCatalogue(const QList<core::Track>& songs) const;

    Parts m_parts;
    std::uint64_t m_request = 0;
    CatalogCardModel m_albums;
};

} // namespace lmp::ui
