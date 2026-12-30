#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include <optional>

#include "ModeServiceFixture.h"
#include "core/account/AccountSessionService.h"
#include "core/mode/ModeService.h"
#include "core/settings/SettingKeys.h"

using lmp::core::account::AccountOperationContext;
using lmp::core::mode::Connectivity;
using lmp::core::mode::ModeService;
using lmp::core::mode::RemoteScope;
using lmp::core::mode::SourceMode;
using lmp::test::ModeServiceFixture;
namespace keys = lmp::core::settings::keys;

// Mode rules, fallbacks, the database context and the remote scope.
class ModeServiceTest : public QObject {
    Q_OBJECT

private slots:
    void firstRunFindsMusicWithAddons();
    void theRetiredApiKeyModeIsReplaced();
    void storedValueIsRead_data();
    void storedValueIsRead();
    void nonTextValueCountsAsFirstRun();
    void startSetsTheDatabaseContext_data();
    void startSetsTheDatabaseContext();
    void availabilityFollowsTheSources();
    void onlyThisPcPausesWhatWasInUse();
    void aSessionTakesOverFromTheAddons();
    void aSessionLeavesOnlyThisPcOn();
    void melometaCanBeSwitchedOff();
    void radiometaCanBeSwitchedOff();
    void accountNeedsASession();
    void enteringAccountUsesTheOwnersLibrary();
    void enteringAddonsNeedsNothing();
    void refusedAccountContextFallsBack();
    void signOutLeavesTheAddons();
    void rejectedSessionLeavesTheAddons();
    void failedRestoreLeavesTheAddons();
    void offlineRestoreKeepsAccount();
    void scopeStartsAtOneOnEveryStart();
    void scopeIsStaleAfterModeChanges_data();
    void scopeIsStaleAfterModeChanges();
    void scopeIsStaleAfterOwnerAndSessionChanges();
    void sessionChangesOutsideAccountKeepTheScope();
    void capabilitiesFollowModeAndConnectivity();
};

void ModeServiceTest::firstRunFindsMusicWithAddons()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Addons"));
}

void ModeServiceTest::theRetiredApiKeyModeIsReplaced()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("ApiKey"));
    fixture.modes.start();
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Addons"));
    QCOMPARE(fixture.contextMode(), QStringLiteral("Addons"));
}

void ModeServiceTest::storedValueIsRead_data()
{
    QTest::addColumn<QString>("stored");
    QTest::addColumn<SourceMode>("mode");
    QTest::newRow("LocalOnly") << QStringLiteral("LocalOnly") << SourceMode::LocalOnly;
    QTest::newRow("Account") << QStringLiteral("Account") << SourceMode::Account;
    QTest::newRow("Addons") << QStringLiteral("Addons") << SourceMode::Addons;
    QTest::newRow("lower case api key") << QStringLiteral("apikey") << SourceMode::LocalOnly;
    QTest::newRow("upper case account") << QStringLiteral("ACCOUNT") << SourceMode::LocalOnly;
    QTest::newRow("leading space") << QStringLiteral(" Addons") << SourceMode::LocalOnly;
    QTest::newRow("trailing space") << QStringLiteral("Account ") << SourceMode::LocalOnly;
    QTest::newRow("unknown name") << QStringLiteral("Offline") << SourceMode::LocalOnly;
    QTest::newRow("number text") << QStringLiteral("2") << SourceMode::LocalOnly;
}

void ModeServiceTest::storedValueIsRead()
{
    QFETCH(QString, stored);
    QFETCH(SourceMode, mode);
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, stored);
    fixture.modes.start();
    QCOMPARE(fixture.modes.mode(), mode);
    // Reading never rewrites the stored value.
    QCOMPARE(fixture.storedMode(), stored);
}

void ModeServiceTest::nonTextValueCountsAsFirstRun()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setInteger(keys::RemoteAccessMode, 1);
    fixture.modes.start();
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Addons"));
}

void ModeServiceTest::startSetsTheDatabaseContext_data()
{
    QTest::addColumn<QString>("stored");
    QTest::addColumn<QString>("context");
    QTest::newRow("LocalOnly") << QStringLiteral("LocalOnly") << QStringLiteral("LocalOnly");
    QTest::newRow("Addons") << QStringLiteral("Addons") << QStringLiteral("Addons");
    // The account context waits for the session to name its owner.
    QTest::newRow("Account") << QStringLiteral("Account") << QStringLiteral("LocalOnly");
}

void ModeServiceTest::startSetsTheDatabaseContext()
{
    QFETCH(QString, stored);
    QFETCH(QString, context);
    ModeServiceFixture fixture;
    QVERIFY(fixture.library.ok());
    QVERIFY(fixture.accounts.setRemoteLibraryContext(QStringLiteral("Account"), QStringLiteral("old-owner")).isOk());
    fixture.session.settings.setString(keys::RemoteAccessMode, stored);
    fixture.modes.start();
    QCOMPARE(fixture.contextMode(), context);
    QCOMPARE(fixture.contextAccount(), QString());
}

void ModeServiceTest::onlyThisPcPausesWhatWasInUse()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("LocalOnly"));
    fixture.modes.start();
    QVERIFY(fixture.modes.onlyThisPc());
    fixture.modes.setOnlyThisPc(false);
    QVERIFY(!fixture.modes.onlyThisPc());
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);

    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    fixture.modes.setOnlyThisPc(true);
    QCOMPARE(fixture.modes.mode(), SourceMode::LocalOnly);
    QCOMPARE(fixture.storedMode(), QStringLiteral("LocalOnly"));
    QCOMPARE(fixture.contextMode(), QStringLiteral("LocalOnly"));
    fixture.modes.setOnlyThisPc(false);
    QCOMPARE(fixture.modes.mode(), SourceMode::Account);
    QCOMPARE(fixture.contextAccount(), QStringLiteral("owner-a"));

    // Already so: nothing in use is left and entered again.
    const RemoteScope scope = fixture.modes.captureScope();
    fixture.modes.setOnlyThisPc(false);
    QVERIFY(fixture.modes.isCurrent(scope));
}

void ModeServiceTest::aSessionTakesOverFromTheAddons()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    fixture.modes.setOnlyThisPc(false);
    QSignalSpy changes(&fixture.modes, &ModeService::changed);
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QCOMPARE(fixture.modes.mode(), SourceMode::Account);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Account"));
    QCOMPARE(fixture.contextAccount(), QStringLiteral("owner-a"));
    QVERIFY(changes.size() >= 1);
}

void ModeServiceTest::aSessionLeavesOnlyThisPcOn()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("LocalOnly"));
    fixture.modes.start();
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.onlyThisPc());
    QVERIFY(fixture.session.service.removeLocalSession());
    QVERIFY(fixture.modes.onlyThisPc());
}

void ModeServiceTest::melometaCanBeSwitchedOff()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    fixture.modes.setOnlyThisPc(false);
    QVERIFY(fixture.modes.capabilities().discoverMusic);

    const RemoteScope scope = fixture.modes.captureScope();
    fixture.modes.setMelometaEnabled(false);
    QVERIFY(!fixture.modes.isCurrent(scope));
    QVERIFY(!fixture.modes.capabilities().discoverMusic);
    QVERIFY(!fixture.modes.capabilities().searchOnline);

    // Still off after another source was in use.
    QVERIFY(fixture.modes.setMode(SourceMode::LocalOnly));
    fixture.modes.setOnlyThisPc(false);
    QVERIFY(!fixture.modes.capabilities().discoverMusic);
}

void ModeServiceTest::radiometaCanBeSwitchedOff()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    fixture.modes.setOnlyThisPc(false);
    QVERIFY(fixture.modes.radiometaInUse());

    QSignalSpy changed(&fixture.modes, &ModeService::changed);
    fixture.modes.setRadiometaEnabled(false);
    fixture.modes.setRadiometaEnabled(false);
    QCOMPARE(changed.count(), 1);
    QVERIFY(!fixture.modes.radiometaInUse());
    QVERIFY(!fixture.modes.capabilities().playStations);
    // Music is found as before.
    QVERIFY(fixture.modes.melometaInUse());

    // On, but another source is in use.
    fixture.modes.setRadiometaEnabled(true);
    QVERIFY(fixture.modes.setMode(SourceMode::LocalOnly));
    QVERIFY(!fixture.modes.radiometaInUse());
}

void ModeServiceTest::availabilityFollowsTheSources()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("LocalOnly"));
    fixture.modes.start();
    QVERIFY(fixture.modes.isAvailable(SourceMode::LocalOnly));
    QVERIFY(fixture.modes.isAvailable(SourceMode::Addons));
    QVERIFY(!fixture.modes.isAvailable(SourceMode::Account));
    QVERIFY(!fixture.modes.hasRemoteAccess());

    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.isAvailable(SourceMode::Account));
    // Available is not the same as current.
    QVERIFY(!fixture.modes.hasRemoteAccess());
}

void ModeServiceTest::accountNeedsASession()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("LocalOnly"));
    fixture.modes.start();
    const RemoteScope before = fixture.modes.captureScope();
    QSignalSpy changes(&fixture.modes, &ModeService::changed);
    QVERIFY(!fixture.modes.setMode(SourceMode::Account));
    QCOMPARE(fixture.modes.mode(), SourceMode::LocalOnly);
    QCOMPARE(fixture.storedMode(), QStringLiteral("LocalOnly"));
    QVERIFY(fixture.modes.isCurrent(before));
    QCOMPARE(changes.size(), 0);
}

void ModeServiceTest::enteringAccountUsesTheOwnersLibrary()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QSignalSpy changes(&fixture.modes, &ModeService::changed);
    QVERIFY(fixture.modes.setMode(SourceMode::Account));
    QCOMPARE(fixture.modes.mode(), SourceMode::Account);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Account"));
    QCOMPARE(fixture.contextMode(), QStringLiteral("Account"));
    QCOMPARE(fixture.contextAccount(), QStringLiteral("owner-a"));
    QVERIFY(fixture.modes.hasRemoteAccess());
    QCOMPARE(changes.size(), 1);

    QVERIFY(fixture.modes.setMode(SourceMode::LocalOnly));
    QCOMPARE(fixture.contextMode(), QStringLiteral("LocalOnly"));
    QCOMPARE(fixture.contextAccount(), QString());
}

void ModeServiceTest::enteringAddonsNeedsNothing()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    QVERIFY(fixture.modes.setMode(SourceMode::Addons));
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Addons"));
    QCOMPARE(fixture.contextMode(), QStringLiteral("Addons"));
    QVERIFY(fixture.modes.hasRemoteAccess());
}

void ModeServiceTest::refusedAccountContextFallsBack()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    fixture.library.database().close();
    QVERIFY(!fixture.modes.setMode(SourceMode::Account));
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Addons"));
}

void ModeServiceTest::signOutLeavesTheAddons()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.setMode(SourceMode::Account));
    QVERIFY(fixture.session.service.removeLocalSession());
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Addons"));
    QCOMPARE(fixture.contextMode(), QStringLiteral("Addons"));
    QCOMPARE(fixture.contextAccount(), QString());
}

void ModeServiceTest::rejectedSessionLeavesTheAddons()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.setMode(SourceMode::Account));
    const std::optional<AccountOperationContext> context = fixture.session.service.captureOperation();
    QVERIFY(context.has_value());
    fixture.session.service.handleUnauthorized(*context);
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.contextMode(), QStringLiteral("Addons"));
}

void ModeServiceTest::failedRestoreLeavesTheAddons()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("Account"));
    fixture.modes.start();
    QCOMPARE(fixture.modes.mode(), SourceMode::Account);
    // No stored session: the restore signs out.
    fixture.session.service.restore();
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.storedMode(), QStringLiteral("Addons"));
}

void ModeServiceTest::offlineRestoreKeepsAccount()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("Account"));
    fixture.modes.start();
    QVERIFY(fixture.restoreOffline(QStringLiteral("owner-b")));
    QCOMPARE(fixture.modes.mode(), SourceMode::Account);
    QVERIFY(fixture.modes.hasRemoteAccess());
    QCOMPARE(fixture.contextMode(), QStringLiteral("Account"));
    QCOMPARE(fixture.contextAccount(), QStringLiteral("owner-b"));
}

void ModeServiceTest::scopeStartsAtOneOnEveryStart()
{
    ModeServiceFixture first;
    first.modes.start();
    const RemoteScope scope = first.modes.captureScope();
    QCOMPARE(scope.mode, SourceMode::Addons);
    QCOMPARE(scope.generation, quint64{1});
    QVERIFY(first.modes.isCurrent(scope));

    ModeServiceFixture restarted;
    restarted.modes.start();
    QCOMPARE(restarted.modes.captureScope().generation, scope.generation);
}

void ModeServiceTest::scopeIsStaleAfterModeChanges_data()
{
    QTest::addColumn<QList<SourceMode>>("changes");
    QTest::newRow("to LocalOnly") << QList<SourceMode>{SourceMode::LocalOnly};
    QTest::newRow("to Addons") << QList<SourceMode>{SourceMode::Addons};
    QTest::newRow("to the same mode") << QList<SourceMode>{SourceMode::Account};
    QTest::newRow("away and back") << QList<SourceMode>{SourceMode::LocalOnly, SourceMode::Account};
}

void ModeServiceTest::scopeIsStaleAfterModeChanges()
{
    QFETCH(QList<SourceMode>, changes);
    ModeServiceFixture fixture;
    fixture.modes.start();
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.setMode(SourceMode::Account));
    const RemoteScope scope = fixture.modes.captureScope();
    for (const SourceMode mode : changes) {
        QVERIFY(fixture.modes.setMode(mode));
    }
    QVERIFY(!fixture.modes.isCurrent(scope));
    QVERIFY(fixture.modes.isCurrent(fixture.modes.captureScope()));
}

void ModeServiceTest::scopeIsStaleAfterOwnerAndSessionChanges()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.setMode(SourceMode::Account));
    const RemoteScope beforeReplacement = fixture.modes.captureScope();
    // Another sign-in on the same mode replaces the owner.
    QVERIFY(fixture.validate(QStringLiteral("owner-b")));
    QCOMPARE(fixture.modes.mode(), SourceMode::Account);
    QVERIFY(!fixture.modes.isCurrent(beforeReplacement));
    QCOMPARE(fixture.contextAccount(), QStringLiteral("owner-b"));

    const RemoteScope beforeSignOut = fixture.modes.captureScope();
    QVERIFY(fixture.session.service.removeLocalSession());
    QVERIFY(!fixture.modes.isCurrent(beforeSignOut));
}

void ModeServiceTest::sessionChangesOutsideAccountKeepTheScope()
{
    ModeServiceFixture fixture;
    fixture.modes.start();
    fixture.modes.setOnlyThisPc(false);
    const RemoteScope scope = fixture.modes.captureScope();
    QSignalSpy changes(&fixture.modes, &ModeService::changed);
    // A sign-in that has only begun does not disturb the addons.
    [[maybe_unused]] const auto outcome = fixture.session.service.beginSignIn();
    QVERIFY(fixture.waitForSession(lmp::core::account::AccountSessionState::SigningIn));
    QVERIFY(fixture.modes.isCurrent(scope));
    QVERIFY(changes.size() >= 1);
    QCOMPARE(fixture.modes.mode(), SourceMode::Addons);
    QCOMPARE(fixture.contextMode(), QStringLiteral("Addons"));
}

void ModeServiceTest::capabilitiesFollowModeAndConnectivity()
{
    ModeServiceFixture fixture;
    fixture.session.settings.setString(keys::RemoteAccessMode, QStringLiteral("LocalOnly"));
    fixture.modes.start();
    QVERIFY(!fixture.modes.capabilities().searchOnline);
    QVERIFY(fixture.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.setMode(SourceMode::Account));
    QVERIFY(fixture.modes.capabilities().browseCatalogue);
    QVERIFY(fixture.modes.capabilities().streamRemoteSongs);
    QVERIFY(!fixture.modes.capabilities().lowQualityOnThisConnection);

    QSignalSpy changes(&fixture.modes, &ModeService::changed);
    fixture.modes.setConnectivity(Connectivity{false, true});
    QCOMPARE(changes.size(), 1);
    QVERIFY(!fixture.modes.capabilities().streamRemoteSongs);
    QVERIFY(fixture.modes.capabilities().lowQualityOnThisConnection);
    fixture.modes.setConnectivity(Connectivity{false, true});
    QCOMPARE(changes.size(), 1);
}

QTEST_GUILESS_MAIN(ModeServiceTest)
#include "tst_mode_service.moc"
