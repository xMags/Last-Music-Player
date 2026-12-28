#pragma once

#include "core/addon/AddonAbility.h"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <optional>

namespace lmp::core {
struct Track;
}

// What addons and the app say to each other (docs/PLAYBACK_ADDONS.md).
namespace lmp::core::addon {

// The only version of the contract this app speaks.
inline constexpr int ContractVersion = 1;

struct AddonManifest {
    QString name;
    int contract = 0;
    // What it offers to whoever asked.
    AddonAbilities abilities;
    // False for an addon that anybody may use.
    bool needsKey = true;
    // Where its logo is; empty when it has none this app may fetch.
    QString logoUrl;

    // It speaks this app's version and offers something of its own.
    [[nodiscard]] bool worksHere() const { return contract == ContractVersion && areUseful(abilities); }
};

// A song an addon offers for the one asked for. Only a guess: the app
// decides (matchingSongs).
struct AddonSong {
    QString id;
    QString title;
    QString artist;
    // 0 when not known.
    qint64 durationMs = 0;
};

// The address requests are built from, out of what the user typed: without
// trailing slashes, and with http:// for a home network or https:// for
// anywhere else when no scheme was typed. Nothing when it is not an address,
// carries a name, password, query or fragment, or is plain http to a host
// outside the home network, where the key could be read on the way.
[[nodiscard]] std::optional<QString> addonAddress(const QString& typed);

// An addon's link, as its page gives it: <address>/<key>/manifest.json, or
// <address>/manifest.json when it needs no key. Only the addon can tell which.
struct AddonLink {
    // Everything before /manifest.json, as addonAddress() returns it: the
    // address of an addon that needs no key.
    QString addressWithoutKey;
    // The two parts for an addon that needs one; empty when there is only an
    // address.
    QString address;
    QString key;
};

// Nothing when what the user typed is not such a link.
[[nodiscard]] std::optional<AddonLink> addonLink(const QString& typed);

// Whether a picture an addon names may be fetched: over https, or from the
// addon's own host.
[[nodiscard]] bool mayFetchPicture(const QString& pictureUrl, const QString& baseUrl);

// The manifest of the addon at `baseUrl`. Nothing when the answer is not one.
[[nodiscard]] std::optional<AddonManifest> parseManifest(const QByteArray& body, const QString& baseUrl);

// The body that asks for `track`, and the details it holds.
[[nodiscard]] QByteArray matchRequest(const Track& track);
[[nodiscard]] QJsonObject songDetails(const Track& track);
// The songs in a match answer, in the addon's order; nothing when it is not
// one.
[[nodiscard]] std::optional<QList<AddonSong>> parseSongs(const QByteArray& body);

} // namespace lmp::core::addon
