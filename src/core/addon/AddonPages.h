#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/addon/AddonClient.h"
#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"

#include <QFuture>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::core::addon {

class AddonList;

// The pages of what an addon found. The addon that found it is asked by its
// id. When that addon is gone or has no such page any more, the others are
// searched for an artist or album of the same name.
//
// GUI thread only, where futures finish.
class AddonPages final : public QObject {
    Q_OBJECT

public:
    using Page = Result<catalog::Detail>;

    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        // Whose listeners to answer for (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    // Everything in `dependencies` outlives this object.
    explicit AddonPages(Dependencies dependencies, QObject* parent = nullptr);

    // Whether the identity is of an addon's artist, album or list.
    [[nodiscard]] static bool isAddons(const account::LibraryArtistIdentity& identity);

    [[nodiscard]] QFuture<Page> artist(const account::LibraryArtistIdentity& identity);
    [[nodiscard]] QFuture<Page> artistNamed(const QString& name);
    // One of an artist's sections in full.
    [[nodiscard]] QFuture<Result<catalog::Shelf>> artistSection(const account::LibraryArtistIdentity& identity,
                                                                catalog::ArtistSection section, const QString& title);
    // An album, a playlist or a podcast. `artist`, when known, tells albums
    // of the same name apart.
    [[nodiscard]] QFuture<Page> list(const account::LibraryArtistIdentity& identity, const QString& artist);

private:
    using IsWanted = std::function<bool(const catalog::CatalogItem&)>;

    [[nodiscard]] QFuture<Page> open(const account::LibraryArtistIdentity& identity);
    // The first artist or album (as `kind` says) a search finds that
    // `isWanted`, at any addon that has pages.
    [[nodiscard]] QFuture<Page> openByName(AddonItemKind kind, const QString& query, const IsWanted& isWanted);

    Dependencies m_deps;
};

} // namespace lmp::core::addon
