#include "core/addon/AddonImport.h"

#include "core/addon/AddonAbility.h"
#include "core/addon/AddonAsk.h"
#include "core/addon/AddonClient.h"
#include "core/addon/AddonList.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/CatalogParser.h"

#include <QCoreApplication>

#include <memory>
#include <optional>

namespace lmp::core::addon {

namespace {

constexpr int kStatusBadRequest = 400;
constexpr int kStatusNotFound = 404;

struct ImportTexts {
    Q_DECLARE_TR_FUNCTIONS(AddonImport)
};

// The addon knows the service, but it does not show this list.
[[nodiscard]] bool isHiddenList(const Failure& failure)
{
    return failure.httpStatus == kStatusNotFound;
}

// The link means nothing to the addon, or there is none to ask.
[[nodiscard]] bool isUnknownLink(const Failure& failure)
{
    return failure.httpStatus == kStatusBadRequest || failure.kind == FailureKind::NotFound;
}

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
    // An addon that knows the link says more than those that do not.
    const auto telling = std::make_shared<std::optional<Failure>>();
    const auto ask = [&client, link, telling](const AddonConnection& addon) {
        return client.importLink(addon, link).then([telling](const Result<catalog::Detail>& list) {
            if (!list && (isHiddenList(list.failure()) || !isUnknownLink(list.failure()))) {
                *telling = list.failure();
            }
            return list;
        });
    };
    const auto hasSongs = [](const catalog::Detail& list) { return !list.tracks.isEmpty(); };
    return askInOrder<catalog::Detail>(context, addons.connections(AddonAbility::Import), ask, hasSongs)
        .then([link, telling](const Result<catalog::Detail>& list) -> Result<ImportedCollection> {
            if (!list) {
                return telling->value_or(list.failure());
            }
            return collectionOf(list.value(), link);
        });
}

QString importFailureText(const Failure& failure)
{
    if (isHiddenList(failure)) {
        return ImportTexts::tr("That playlist is private or no longer there. Make it public, then try again.");
    }
    if (isUnknownLink(failure)) {
        return ImportTexts::tr("None of your addons can import from this link.");
    }
    return ImportTexts::tr("Your addon could not read that link. Try again later.");
}

} // namespace lmp::core::addon
