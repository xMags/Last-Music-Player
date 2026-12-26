#include "core/addon/AddonRadio.h"

#include "core/addon/AddonAnswers.h"
#include "core/addon/AddonAsk.h"
#include "core/addon/AddonItems.h"
#include "core/addon/AddonList.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/CatalogParser.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace lmp::core::addon {

namespace {

[[nodiscard]] QFuture<AddonRadio::Songs> nothingLikeIt()
{
    return QtFuture::makeReadyValueFuture(
        AddonRadio::Songs(Failure::of(FailureKind::NotFound, QStringLiteral("no addon has songs like it"))));
}

} // namespace

AddonRadio::AddonRadio(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
}

QFuture<AddonRadio::Songs> AddonRadio::like(const Track& song)
{
    const std::optional<AddonSongIdentity> own = addonSongIdentity(song);
    if (own && own->kind != AddonSongKind::Song) {
        return nothingLikeIt();
    }

    const auto isItsOwn = [own](const AddonConnection& addon) { return own && addon.addonId == own->addonId; };
    QList<AddonConnection> addons = m_deps.addons.connections(AddonAbility::Radio);
    std::stable_partition(addons.begin(), addons.end(), isItsOwn);
    return askAll(addons, [this, song, own, isItsOwn](const AddonConnection& addon) {
        return m_deps.client.radio(addon, {.songId = isItsOwn(addon) ? own->songId : QString(),
                                           .artistId = {},
                                           .song = song});
    });
}

QFuture<AddonRadio::Songs> AddonRadio::likeArtist(const QString& name)
{
    const auto playMore = [this, name](const AddonConnection& addon, const Result<AddonFindings>& answer) {
        if (!answer) {
            return QtFuture::makeReadyValueFuture(Songs(answer.failure()));
        }
        const QList<catalog::CatalogItem>& artists = answer.value().found.artists;
        const auto artist = std::ranges::find_if(
            artists, [&name](const catalog::CatalogItem& found) { return isSameName(found.title, name); });
        return artist == artists.end()
            ? nothingLikeIt()
            : m_deps.client.radio(addon, {.songId = {}, .artistId = artist->catalogId, .song = {}});
    };
    return askAll(m_deps.addons.connections(AddonAbility::Search | AddonAbility::Radio),
                  [this, name, playMore](const AddonConnection& addon) {
                      return m_deps.client.search(addon, name, m_deps.country())
                          .then(this, [addon, playMore](const Result<AddonFindings>& answer) {
                              return playMore(addon, answer);
                          })
                          .unwrap();
                  });
}

QFuture<AddonRadio::Songs> AddonRadio::search(const QString& query)
{
    return askAll(m_deps.addons.connections(AddonAbility::Search), [this, query](const AddonConnection& addon) {
        return m_deps.client.search(addon, query, m_deps.country())
            .then([](const Result<AddonFindings>& answer) -> Songs {
                if (!answer) {
                    return answer.failure();
                }
                return answer.value().found.songs;
            });
    });
}

QFuture<AddonRadio::Songs> AddonRadio::askAll(const QList<AddonConnection>& addons, const Ask& ask)
{
    return askInOrder<QList<Track>>(this, addons, ask, [](const QList<Track>& songs) { return !songs.isEmpty(); });
}

} // namespace lmp::core::addon
