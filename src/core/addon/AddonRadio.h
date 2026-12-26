#pragma once

#include "core/addon/AddonAbility.h"
#include "core/addon/AddonClient.h"
#include "core/async/Result.h"
#include "core/model/Track.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::core::addon {

class AddonList;

// More songs to go on with, from the addons in the user's order; the next one
// is asked when one has none. Requests name one song or one artist, never the
// library they are from.
//
// GUI thread only, where futures finish.
class AddonRadio final : public QObject {
    Q_OBJECT

public:
    using Songs = Result<QList<Track>>;

    struct Dependencies {
        AddonList& addons;
        AddonClient& client;
        // Whose listeners to answer for (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    // Everything in `dependencies` outlives this object.
    explicit AddonRadio(Dependencies dependencies, QObject* parent = nullptr);

    // Songs that go with this one. The addon it came from is asked first.
    // Nothing goes with a podcast's episode or a station.
    [[nodiscard]] QFuture<Songs> like(const Track& song);
    // Songs by an artist and by others like them.
    [[nodiscard]] QFuture<Songs> likeArtist(const QString& name);
    // The songs a search finds.
    [[nodiscard]] QFuture<Songs> search(const QString& query);

private:
    using Ask = std::function<QFuture<Songs>(const AddonConnection&)>;

    [[nodiscard]] QFuture<Songs> askAll(const QList<AddonConnection>& addons, const Ask& ask);

    Dependencies m_deps;
};

} // namespace lmp::core::addon
