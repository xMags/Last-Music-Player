#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <algorithm>
#include <optional>

#include "FakePlaybackClock.h"
#include "ModeServiceFixture.h"
#include "core/addon/AddonAbility.h"
#include "core/addon/AddonContract.h"
#include "core/addon/AddonList.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/net/HttpMessage.h"

namespace lmp::test {

// Playback addons in use, on the fake network: every addon answers under the
// same paths, so requests tell them apart by their host.
class AddonsFixture : public ModeServiceFixture {
public:
    AddonsFixture()
        : ModeServiceFixture(true)
    {
        (void)modes.start();
        isReady = modes.setMode(core::mode::SourceMode::Addons);
    }

    // An addon that plays any song and offers this too: its id, or nothing
    // when it could not be added.
    [[nodiscard]] QString add(const QString& host, core::addon::AddonAbilities abilities)
    {
        return addOnly(host, abilities | core::addon::PlaysAnySong);
    }

    // One that offers nothing else.
    [[nodiscard]] QString addOnly(const QString& host, core::addon::AddonAbilities abilities)
    {
        transport().script(QStringLiteral("/v1/match"), FakeHttpTransport::failed(core::FailureKind::InvalidResponse, 400));
        const auto outcome = outcomeOf(addons.add(
            core::addon::FoundAddon{host, QStringLiteral("https://") + host, abilities, {}}, QStringLiteral("key")));
        transport().requests.clear();
        return outcome == core::addon::AddOutcome::Added ? addons.addons().last().id : QString();
    }

    [[nodiscard]] FakeHttpTransport& transport() { return session.transport; }

    // Whose turn it was, in order: the hosts asked for `path`.
    [[nodiscard]] QStringList hostsAsked(const QString& path)
    {
        QStringList hosts;
        for (const core::net::HttpRequest& request : transport().requests) {
            if (request.url.path() == path) {
                hosts.append(request.url.host());
            }
        }
        return hosts;
    }

    [[nodiscard]] QByteArray lastQuery() { return transport().requests.last().url.query(QUrl::FullyEncoded).toLatin1(); }
    [[nodiscard]] QByteArray lastBody() { return transport().requests.last().body; }

    [[nodiscard]] static core::Track addonSong(const QString& addonId, const QString& songId,
                                               core::addon::AddonSongKind kind = core::addon::AddonSongKind::Song)
    {
        core::Track song;
        song.title = QStringLiteral("Blue Sky");
        song.artist = QStringLiteral("Example Artist");
        song.sourceKind = QStringLiteral("remote");
        song.origin = core::addon::AddonOrigin;
        song.sourceUrl = core::addon::addonSongSourceUrl({addonId, songId, kind});
        return song;
    }

    [[nodiscard]] static QByteArray songJson(const QByteArray& id, const QByteArray& title = "Blue Sky",
                                             const QByteArray& artist = "Example Artist")
    {
        return R"({"id":")" + id + R"(","title":")" + title + R"(","artists":[")" + artist + R"("]})";
    }

    [[nodiscard]] static FakeHttpTransport::Outcome songs(const QByteArrayList& entries)
    {
        return FakeHttpTransport::ok(R"({"songs":[)" + entries.join(',') + "]}");
    }

    bool isReady = false;
    FakePlaybackClock clock;
};

} // namespace lmp::test
