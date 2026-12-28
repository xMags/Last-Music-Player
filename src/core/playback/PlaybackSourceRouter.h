#pragma once

#include "core/playback/TrackSourceResolver.h"

#include <QString>

#include <functional>

namespace lmp::core {

namespace mode {
class ModeService;
}

// Sends each song to the resolver for where it lives. A song from this PC
// goes to the local resolver. A remote song (kind "remote", or an http(s)
// path or source address) goes to the account resolver in Account mode and
// to the addon resolver in Addons mode with a playback addon; otherwise it
// cannot play (NotAvailable). A station of Radiometa goes to Radiometa there,
// also without a playback addon.
//
// GUI thread only.
class PlaybackSourceRouter final : public TrackSourceResolver {
public:
    // Every dependency must outlive this object.
    PlaybackSourceRouter(TrackSourceResolver& local, TrackSourceResolver& account, TrackSourceResolver& addons,
                         TrackSourceResolver& radiometa, const mode::ModeService& mode);

    // A finished download of a remote song plays before anything is asked
    // of the network, in every mode (the earlier versions' order).
    void setDownloadLookup(std::function<QString(const Track&)> lookup) { m_downloaded = std::move(lookup); }

    // Whether the router treats `track` as remote.
    [[nodiscard]] static bool isRemote(const Track& track);
    // A song with its own file on this PC (a downloaded song too, which keeps
    // the address it came from, and its account identity): played from the
    // file while it is there.
    [[nodiscard]] static bool playsFromDisk(const Track& track);

    // Whether `track` can play with the current source: a song of this PC
    // or a downloaded one always, a remote song while a source that streams
    // (Account or a playback addon) is in use. Asks nothing of the network.
    [[nodiscard]] bool canPlay(const Track& track) const;
    // The file on this PC `track` plays from: its own, or its finished
    // download; empty when it streams (or cannot play).
    [[nodiscard]] QString localFile(const Track& track) const;

    [[nodiscard]] QFuture<Result<TrackSource>> resolve(const Track& track) override;
    [[nodiscard]] QFuture<Result<TrackSource>> refresh(const Track& track) override;

private:
    [[nodiscard]] bool addonPlays(const Track& track) const;
    // Nothing when `track` has to be refused.
    [[nodiscard]] TrackSourceResolver* remoteResolver(const Track& track) const;

    TrackSourceResolver& m_local;
    TrackSourceResolver& m_account;
    TrackSourceResolver& m_addons;
    TrackSourceResolver& m_radiometa;
    const mode::ModeService& m_mode;
    std::function<QString(const Track&)> m_downloaded;
};

} // namespace lmp::core
