#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/model/Track.h"

#include <QString>
#include <QtGlobal>

#include <optional>

// Which artist, album or list of which addon a page is about.
namespace lmp::core::addon {

enum class AddonItemKind : quint8 { Artist, Album, Playlist, Podcast };

struct AddonItemIdentity {
    // The addon's id in this app (PlaybackAddon::id).
    QString addonId;
    AddonItemKind kind = AddonItemKind::Artist;
    // Its id at the addon; empty when only its name is known.
    QString itemId;

    friend bool operator==(const AddonItemIdentity&, const AddonItemIdentity&) = default;
};

// The form in which pages, follows and saved lists keep it. Its sourceUrl
// opens nothing and carries neither the addon's address nor its key.
[[nodiscard]] account::LibraryArtistIdentity addonPageIdentity(const AddonItemIdentity& item, const QString& name);
// Nothing for what no addon found.
[[nodiscard]] std::optional<AddonItemIdentity> addonItemIdentity(const account::LibraryArtistIdentity& identity);
// The kind and ids a link made by addonPageIdentity() names.
[[nodiscard]] std::optional<AddonItemIdentity> addonItemOfUrl(const QString& sourceUrl);

// The pages of an addon's song: its first artist, and its album. The artist
// is known at least by name; the album only when the addon named it. For an
// episode the album is its podcast, and nobody is its artist, nor a station's.
[[nodiscard]] std::optional<account::LibraryArtistIdentity> addonArtistOf(const Track& song);
[[nodiscard]] std::optional<account::LibraryArtistIdentity> addonAlbumOf(const Track& song);

} // namespace lmp::core::addon
