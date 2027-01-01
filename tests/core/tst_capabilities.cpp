#include <QByteArray>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTest>

#include <array>

#include "core/account/AccountSessionState.h"
#include "core/mode/Capabilities.h"

using lmp::core::account::AccountSessionState;
using lmp::core::mode::Capabilities;
using lmp::core::mode::CapabilityInputs;
using lmp::core::mode::isSourceModeAvailable;
using lmp::core::mode::ModeConditions;
using lmp::core::mode::SourceMode;

namespace {

struct Row {
    const char* name;
    bool Capabilities::*member;
    // Expected with every condition met, for LocalOnly and Account.
    std::array<bool, 2> ready;
};

// One entry per row of the capability matrix.
const std::array kRows{
    Row{"searchOnline", &Capabilities::searchOnline, {false, true}},
    Row{"discoverMusic", &Capabilities::discoverMusic, {false, false}},
    Row{"offerPlaybackSource", &Capabilities::offerPlaybackSource, {false, false}},
    Row{"browseCatalogue", &Capabilities::browseCatalogue, {false, true}},
    Row{"chooseRegion", &Capabilities::chooseRegion, {false, true}},
    Row{"serverTakesCountry", &Capabilities::serverTakesCountry, {false, false}},
    Row{"showCatalogueHome", &Capabilities::showCatalogueHome, {false, true}},
    Row{"showLyrics", &Capabilities::showLyrics, {false, true}},
    Row{"lookUpMissingDetails", &Capabilities::lookUpMissingDetails, {false, false}},
    Row{"playRadio", &Capabilities::playRadio, {false, true}},
    Row{"streamRemoteSongs", &Capabilities::streamRemoteSongs, {false, true}},
    Row{"playAddonSongs", &Capabilities::playAddonSongs, {false, false}},
    Row{"playRadiometa", &Capabilities::playRadiometa, {false, false}},
    Row{"prepareUpcomingSongs", &Capabilities::prepareUpcomingSongs, {false, false}},
    Row{"downloadSongs", &Capabilities::downloadSongs, {false, true}},
    Row{"castToDevices", &Capabilities::castToDevices, {false, true}},
    Row{"openOnlineArtistPages", &Capabilities::openOnlineArtistPages, {false, true}},
    Row{"openOnlineAlbumPages", &Capabilities::openOnlineAlbumPages, {false, true}},
    Row{"loadArtistPictures", &Capabilities::loadArtistPictures, {false, true}},
    Row{"importFromLink", &Capabilities::importFromLink, {false, true}},
    Row{"followArtistsOnServer", &Capabilities::followArtistsOnServer, {false, true}},
    Row{"browseServerArtistList", &Capabilities::browseServerArtistList, {false, true}},
    Row{"editServerPlaylists", &Capabilities::editServerPlaylists, {false, true}},
    Row{"likeOnServer", &Capabilities::likeOnServer, {false, true}},
    Row{"recordServerHistory", &Capabilities::recordServerHistory, {false, true}},
    Row{"clearServerHistory", &Capabilities::clearServerHistory, {false, true}},
    Row{"syncLibrary", &Capabilities::syncLibrary, {false, true}},
    Row{"importLocalHistory", &Capabilities::importLocalHistory, {false, true}},
    Row{"showAccountProfile", &Capabilities::showAccountProfile, {false, true}},
    Row{"chooseLowQualityStreams", &Capabilities::chooseLowQualityStreams, {false, true}},
    Row{"lowQualityOnThisConnection", &Capabilities::lowQualityOnThisConnection, {false, true}},
    Row{"createShareLinks", &Capabilities::createShareLinks, {false, true}},
    Row{"controlOtherDevices", &Capabilities::controlOtherDevices, {false, true}},
    Row{"playPodcasts", &Capabilities::playPodcasts, {false, true}},
    Row{"playStations", &Capabilities::playStations, {false, true}},
    Row{"skipTalking", &Capabilities::skipTalking, {false, false}},
};

constexpr std::array kModes{SourceMode::LocalOnly, SourceMode::Account};

[[nodiscard]] const char* modeLabel(SourceMode mode)
{
    return mode == SourceMode::Account ? "Account" : "LocalOnly";
}

[[nodiscard]] qsizetype modeIndex(SourceMode mode)
{
    return mode == SourceMode::Account ? 1 : 0;
}

// Every condition met: a validated account on a build with a service, online
// and metered.
[[nodiscard]] CapabilityInputs readyInputs(SourceMode mode)
{
    CapabilityInputs inputs;
    inputs.mode = mode;
    inputs.conditions = ModeConditions{true, AccountSessionState::Validated};
    inputs.connectivity = {true, true};
    return inputs;
}

// Checks every row: the rows named in `onlyTrue` are true, all others false.
void expectOnly(const CapabilityInputs& inputs, const QSet<QString>& onlyTrue)
{
    const Capabilities capabilities = Capabilities::compute(inputs);
    for (const Row& row : kRows) {
        const bool expected = onlyTrue.contains(QString::fromLatin1(row.name));
        QVERIFY2(capabilities.*row.member == expected, row.name);
    }
}

// The rows that are true with every condition met in `mode`, minus `removed`.
[[nodiscard]] QSet<QString> readyRowsExcept(SourceMode mode, const QStringList& removed = {})
{
    QSet<QString> rows;
    for (const Row& row : kRows) {
        const QString name = QString::fromLatin1(row.name);
        if (row.ready[static_cast<std::size_t>(modeIndex(mode))] && !removed.contains(name)) {
            rows.insert(name);
        }
    }
    return rows;
}

} // namespace

class CapabilitiesTest : public QObject {
    Q_OBJECT

private slots:
    void matrixWithEveryConditionMet_data();
    void matrixWithEveryConditionMet();
    void modeAvailability_data();
    void modeAvailability();
    void offlineSessionDoesNotSync();
    void accountWithoutSessionOffersNothing_data();
    void accountWithoutSessionOffersNothing();
    void buildWithoutServiceKeepsOnlyTheProfile_data();
    void buildWithoutServiceKeepsOnlyTheProfile();
    void noNetworkStopsStreaming_data();
    void noNetworkStopsStreaming();
    void aServerThatKeepsItsHistoryOffersNoClearing();
    void lowQualityOnlyOnMeteredConnections();
    void anAccountLendsNothingToOfflineMode();
    void melometaFindsMusicButPlaysNone();
    void radiometaPlaysStationsByItself();
    void radiometaWorksBesideAChosenServer();
    void aPlaybackAddonPlaysWhatMelometaFinds();
    void aPlaybackAddonOffersWhatItNames_data();
    void aPlaybackAddonOffersWhatItNames();
    void anAddonForOneThingPlaysOnlyItsOwn();
};

void CapabilitiesTest::matrixWithEveryConditionMet_data()
{
    QTest::addColumn<int>("row");
    QTest::addColumn<SourceMode>("mode");
    for (int row = 0; row < static_cast<int>(kRows.size()); ++row) {
        for (const SourceMode mode : kModes) {
            QTest::addRow("%s %s", kRows[static_cast<std::size_t>(row)].name, modeLabel(mode)) << row << mode;
        }
    }
}

void CapabilitiesTest::matrixWithEveryConditionMet()
{
    QFETCH(int, row);
    QFETCH(SourceMode, mode);
    const Row& entry = kRows[static_cast<std::size_t>(row)];
    const Capabilities capabilities = Capabilities::compute(readyInputs(mode));
    QCOMPARE(capabilities.*entry.member, entry.ready[static_cast<std::size_t>(modeIndex(mode))]);
}

void CapabilitiesTest::modeAvailability_data()
{
    QTest::addColumn<SourceMode>("mode");
    QTest::addColumn<bool>("service");
    QTest::addColumn<AccountSessionState>("session");
    QTest::addColumn<bool>("available");
    using State = AccountSessionState;
    QTest::newRow("local always") << SourceMode::LocalOnly << false << State::SignedOut << true;
    QTest::newRow("addons always") << SourceMode::Addons << false << State::SignedOut << true;
    QTest::newRow("account validated") << SourceMode::Account << true << State::Validated << true;
    QTest::newRow("account offline") << SourceMode::Account << true << State::Offline << true;
    QTest::newRow("account signing in") << SourceMode::Account << true << State::SigningIn << false;
    QTest::newRow("account signed out") << SourceMode::Account << true << State::SignedOut << false;
    QTest::newRow("account without service") << SourceMode::Account << false << State::Validated << false;
    QTest::newRow("offline without service") << SourceMode::Account << false << State::Offline << false;
}

void CapabilitiesTest::modeAvailability()
{
    QFETCH(SourceMode, mode);
    QFETCH(bool, service);
    QFETCH(AccountSessionState, session);
    QFETCH(bool, available);
    QCOMPARE(isSourceModeAvailable(mode, ModeConditions{service, session}), available);
}

void CapabilitiesTest::offlineSessionDoesNotSync()
{
    CapabilityInputs inputs = readyInputs(SourceMode::Account);
    inputs.conditions.sessionState = AccountSessionState::Offline;
    expectOnly(inputs, readyRowsExcept(SourceMode::Account,
                                       {QStringLiteral("syncLibrary"), QStringLiteral("importLocalHistory"),
                                        QStringLiteral("controlOtherDevices")}));
}

void CapabilitiesTest::accountWithoutSessionOffersNothing_data()
{
    QTest::addColumn<AccountSessionState>("session");
    QTest::newRow("signed out") << AccountSessionState::SignedOut;
    QTest::newRow("signing in") << AccountSessionState::SigningIn;
}

void CapabilitiesTest::accountWithoutSessionOffersNothing()
{
    QFETCH(AccountSessionState, session);
    CapabilityInputs inputs = readyInputs(SourceMode::Account);
    inputs.conditions.sessionState = session;
    expectOnly(inputs, {});
}

void CapabilitiesTest::buildWithoutServiceKeepsOnlyTheProfile_data()
{
    QTest::addColumn<AccountSessionState>("session");
    QTest::newRow("validated") << AccountSessionState::Validated;
    QTest::newRow("offline") << AccountSessionState::Offline;
}

void CapabilitiesTest::buildWithoutServiceKeepsOnlyTheProfile()
{
    QFETCH(AccountSessionState, session);
    CapabilityInputs inputs = readyInputs(SourceMode::Account);
    inputs.conditions.accountServiceAvailable = false;
    inputs.conditions.sessionState = session;
    expectOnly(inputs, {QStringLiteral("showAccountProfile")});
}

void CapabilitiesTest::noNetworkStopsStreaming_data()
{
    QTest::addColumn<SourceMode>("mode");
    QTest::newRow("LocalOnly") << SourceMode::LocalOnly;
    QTest::newRow("Account") << SourceMode::Account;
}

void CapabilitiesTest::noNetworkStopsStreaming()
{
    QFETCH(SourceMode, mode);
    CapabilityInputs inputs = readyInputs(mode);
    inputs.connectivity.online = false;
    expectOnly(inputs, readyRowsExcept(mode, {QStringLiteral("playRadio"), QStringLiteral("streamRemoteSongs"),
                                              QStringLiteral("controlOtherDevices")}));
}

void CapabilitiesTest::aServerThatKeepsItsHistoryOffersNoClearing()
{
    CapabilityInputs inputs = readyInputs(SourceMode::Account);
    inputs.accountServerFeatures = QStringList{QStringLiteral("lasting-history")};
    QVERIFY(!Capabilities::compute(inputs).clearServerHistory);
    QVERIFY(Capabilities::compute(inputs).recordServerHistory);
}

void CapabilitiesTest::lowQualityOnlyOnMeteredConnections()
{
    CapabilityInputs inputs = readyInputs(SourceMode::Account);
    inputs.connectivity.metered = false;
    expectOnly(inputs, readyRowsExcept(SourceMode::Account, {QStringLiteral("lowQualityOnThisConnection")}));
}

// Another source being ready must never lend it a feature.
void CapabilitiesTest::anAccountLendsNothingToOfflineMode()
{
    expectOnly(readyInputs(SourceMode::LocalOnly), {});
}

void CapabilitiesTest::melometaFindsMusicButPlaysNone()
{
    expectOnly(readyInputs(SourceMode::Addons),
               {QStringLiteral("discoverMusic"), QStringLiteral("searchOnline"),
                QStringLiteral("openOnlineArtistPages"), QStringLiteral("openOnlineAlbumPages"),
                QStringLiteral("loadArtistPictures"), QStringLiteral("showLyrics"),
                QStringLiteral("offerPlaybackSource"), QStringLiteral("playStations"),
                QStringLiteral("playRadiometa")});

    // Background lookups wait for a connection that isn't paid per byte.
    CapabilityInputs unmetered = readyInputs(SourceMode::Addons);
    unmetered.connectivity.metered = false;
    QVERIFY(Capabilities::compute(unmetered).lookUpMissingDetails);
    unmetered.connectivity.online = false;
    QVERIFY(!Capabilities::compute(unmetered).lookUpMissingDetails);

    CapabilityInputs switchedOff = readyInputs(SourceMode::Addons);
    switchedOff.melometaEnabled = false;
    switchedOff.radiometaEnabled = false;
    expectOnly(switchedOff, {QStringLiteral("offerPlaybackSource")});
}

void CapabilitiesTest::radiometaPlaysStationsByItself()
{
    CapabilityInputs inputs = readyInputs(SourceMode::Addons);
    inputs.melometaEnabled = false;
    expectOnly(inputs, {QStringLiteral("playStations"), QStringLiteral("playRadiometa"),
                        QStringLiteral("offerPlaybackSource")});

    // The page stays without a network, but nothing plays.
    inputs.connectivity.online = false;
    expectOnly(inputs, {QStringLiteral("playStations"), QStringLiteral("offerPlaybackSource")});
}

void CapabilitiesTest::radiometaWorksBesideAChosenServer()
{
    CapabilityInputs inputs = readyInputs(SourceMode::Account);
    // The built-in service has stations of its own.
    QVERIFY(!Capabilities::compute(inputs).playRadiometa);

    inputs.accountServerFeatures = QStringList();
    QVERIFY(Capabilities::compute(inputs).playStations);
    QVERIFY(Capabilities::compute(inputs).playRadiometa);
    inputs.connectivity.online = false;
    QVERIFY(!Capabilities::compute(inputs).playRadiometa);

    inputs.radiometaEnabled = false;
    QVERIFY(!Capabilities::compute(inputs).playStations);
    inputs.accountServerFeatures = QStringList{QStringLiteral("stations")};
    QVERIFY(Capabilities::compute(inputs).playStations);
}

void CapabilitiesTest::aPlaybackAddonPlaysWhatMelometaFinds()
{
    CapabilityInputs inputs = readyInputs(SourceMode::Addons);
    inputs.melometaEnabled = false;
    inputs.radiometaEnabled = false;
    inputs.addonAbilities = lmp::core::addon::PlaysAnySong;
    expectOnly(inputs, {QStringLiteral("streamRemoteSongs"), QStringLiteral("playAddonSongs"),
                        QStringLiteral("prepareUpcomingSongs")});

    inputs.connectivity.online = false;
    expectOnly(inputs, {});

    // It lends nothing to the other sources.
    CapabilityInputs offline = readyInputs(SourceMode::LocalOnly);
    offline.addonAbilities = lmp::core::addon::PlaysAnySong;
    expectOnly(offline, {});
}

void CapabilitiesTest::aPlaybackAddonOffersWhatItNames_data()
{
    using lmp::core::addon::AddonAbility;
    QTest::addColumn<AddonAbility>("ability");
    QTest::addColumn<QStringList>("features");
    const auto row = [](const char* name, AddonAbility ability, const QStringList& features) {
        QTest::newRow(name) << ability << features;
    };
    row("search", AddonAbility::Search, {QStringLiteral("discoverMusic"), QStringLiteral("searchOnline")});
    row("pages", AddonAbility::Pages,
        {QStringLiteral("discoverMusic"), QStringLiteral("openOnlineArtistPages"),
         QStringLiteral("openOnlineAlbumPages"), QStringLiteral("loadArtistPictures")});
    row("radio", AddonAbility::Radio, {QStringLiteral("playRadio")});
    row("home", AddonAbility::HomeRows, {QStringLiteral("discoverMusic")});
    row("moods", AddonAbility::Moods, {QStringLiteral("discoverMusic")});
    row("import", AddonAbility::Import, {QStringLiteral("importFromLink")});
    row("lyrics", AddonAbility::Lyrics, {QStringLiteral("showLyrics")});
    row("download", AddonAbility::Download, {QStringLiteral("downloadSongs")});
    row("skips", AddonAbility::Skips, {QStringLiteral("skipTalking")});
    row("podcasts", AddonAbility::Podcasts, {QStringLiteral("playPodcasts")});
    row("stations", AddonAbility::Stations, {QStringLiteral("playStations")});
}

void CapabilitiesTest::aPlaybackAddonOffersWhatItNames()
{
    QFETCH(const lmp::core::addon::AddonAbility, ability);
    QFETCH(const QStringList, features);
    CapabilityInputs inputs = readyInputs(SourceMode::Addons);
    inputs.melometaEnabled = false;
    inputs.radiometaEnabled = false;
    inputs.addonAbilities = lmp::core::addon::PlaysAnySong | ability;
    QSet<QString> expected(features.begin(), features.end());
    expected.insert(QStringLiteral("streamRemoteSongs"));
    expected.insert(QStringLiteral("playAddonSongs"));
    expected.insert(QStringLiteral("prepareUpcomingSongs"));
    expectOnly(inputs, expected);

    // Not while it is switched off, and not for the other sources.
    inputs.addonAbilities = {};
    expectOnly(inputs, {QStringLiteral("offerPlaybackSource")});
    CapabilityInputs offline = readyInputs(SourceMode::LocalOnly);
    offline.addonAbilities = lmp::core::addon::PlaysAnySong | ability;
    expectOnly(offline, {});
}

void CapabilitiesTest::anAddonForOneThingPlaysOnlyItsOwn()
{
    using lmp::core::addon::AddonAbility;
    CapabilityInputs inputs = readyInputs(SourceMode::Addons);
    inputs.melometaEnabled = false;
    inputs.radiometaEnabled = false;
    inputs.addonAbilities = AddonAbility::Stations | AddonAbility::Stream;
    expectOnly(inputs, {QStringLiteral("playStations"), QStringLiteral("playAddonSongs"),
                        QStringLiteral("offerPlaybackSource")});

    inputs.addonAbilities = AddonAbility::Lyrics;
    expectOnly(inputs, {QStringLiteral("showLyrics"), QStringLiteral("offerPlaybackSource")});
}

QTEST_GUILESS_MAIN(CapabilitiesTest)
#include "tst_capabilities.moc"
