#include "core/addon/AddonImport.h"

#include "core/addon/AddonAbility.h"
#include "core/addon/AddonAsk.h"
#include "core/addon/AddonClient.h"
#include "core/addon/AddonList.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/CatalogParser.h"

namespace lmp::core::addon {

namespace {

[[nodiscard]] ImportedCollection collectionOf(const catalog::Detail& list, const QString& link)
{
    ImportedCollection collection;
    collection.title = list.item.title;
    collection.artist = catalog::bylineOf(list.item);
    collection.provider = AddonOrigin;
    collection.sourceUrl = link;
    collection.artworkUrl = list.item.artworkUrl;
    collection.kind = list.item.type == catalog::ResourceType::Album ? QStringLiteral("album")
                                                                    : QStringLiteral("playlist");
    collection.tracks = list.tracks;
    return collection;
}

} // namespace

QFuture<Result<ImportedCollection>> importFromAddons(QObject* context, const AddonList& addons, AddonClient& client,
                                                     const QString& link)
{
    const auto ask = [&client, link](const AddonConnection& addon) { return client.importLink(addon, link); };
    const auto hasSongs = [](const catalog::Detail& list) { return !list.tracks.isEmpty(); };
    return askInOrder<catalog::Detail>(context, addons.connections(AddonAbility::Import), ask, hasSongs)
        .then([link](const Result<catalog::Detail>& list) -> Result<ImportedCollection> {
            if (!list) {
                return list.failure();
            }
            return collectionOf(list.value(), link);
        });
}

} // namespace lmp::core::addon
