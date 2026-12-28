#pragma once

#include <memory>

#include "../core/AddonsFixture.h"
#include "../core/InlineDatabaseReadRunner.h"
#include "../core/PlayerFixture.h"
#include "core/addon/AddonBroadcasts.h"
#include "core/db/CollectionRepository.h"
#include "core/db/DatabaseReader.h"
#include "core/db/GroupQueries.h"
#include "core/db/TrackRepository.h"
#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/stations/SavedStations.h"
#include "ui/broadcasts/StationsViewModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/tracks/TrackMenuController.h"

namespace lmp::test {

// The Live radio page's view model over one addon on a fake network, and all it needs.
struct StationsFixture {
    static constexpr QLatin1StringView Path{"/v1/stations"};

    StationsFixture()
        : addonId(addons.add(QStringLiteral("one.example.test"), core::addon::AddonAbility::Stations))
        , player(playback.makeController())
    {
        addons.modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | core::addon::AddonAbility::Stations);
        for (int number = 1; number <= 4; ++number) {
            addPlayed(number);
        }
    }

    // A station that was played before.
    void addPlayed(int number)
    {
        core::Track track = AddonsFixture::addonSong(addonId, QStringLiteral("played-%1").arg(number),
                                                     core::addon::AddonSongKind::Station);
        track.title = QStringLiteral("Played %1").arg(number);
        track.artist = QStringLiteral("India");
        const QString key = core::catalogSourceKey(track);
        (void)tracks.upsertRemoteTrack(track, key);
        (void)tracks.recordPlayback(key, static_cast<quint64>(number));
    }

    void answerWith(const FakeHttpTransport::Outcome& answer) { addons.transport().script(QString(Path), answer); }

    AddonsFixture addons;
    QString addonId;
    PlayerFixture playback;
    std::unique_ptr<core::PlayerController> player;
    core::db::DatabaseReader reader{std::make_unique<InlineDatabaseReadRunner>(addons.library.database())};
    core::db::TrackRepository tracks{addons.library.database()};
    core::db::CollectionRepository collections{addons.library.database()};
    core::db::GroupQueries groups{addons.library.database()};
    core::UserDataOperationGate gate;
    core::db::SavedStationRepository savedRows{addons.library.database()};
    core::stations::SavedStations saved{savedRows, gate};
    core::TrackActions actions{core::TrackActions::Dependencies{*player, tracks, collections, groups, addons.modes,
                                                                gate, nullptr, &saved}};
    ui::TrackMenuController menu{actions};
    ui::Navigator navigator;
    core::addon::AddonBroadcasts broadcasts{{.addons = addons.addons, .client = addons.addonClient}};
    ui::StationsViewModel stations{ui::StationsViewModel::Parts{
        broadcasts, reader, actions, *player, menu, navigator, [] { return QStringLiteral("in"); }}};
};

} // namespace lmp::test
