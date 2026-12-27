#include <QObject>
#include <QString>
#include <QTest>

#include <optional>

#include "FakeCredentialStore.h"
#include "core/account/SecretStore.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::account::SecretStore;
using lmp::platform::CredentialRemoval;
using lmp::test::FakeCredentialStore;

namespace {

// The stored text, or a marker for "no credential" and for a failed read.
QString valueOf(const Result<std::optional<QString>>& result)
{
    if (!result) {
        return QStringLiteral("<failed>");
    }
    return result.value().value_or(QStringLiteral("<none>"));
}

} // namespace

class SecretStoreTest : public QObject {
    Q_OBJECT

private slots:
    void targetNamesAreTheInstalledOnes();
    void readWriteRemoveTheSession();
    void theRetiredApiKeyIsRemovedAlone();
    void conditionalRemovalKeepsAReplacedSession();
    void emptyExpectedSessionNeverMatches();
};

void SecretStoreTest::targetNamesAreTheInstalledOnes()
{
    QCOMPARE(QString(SecretStore::AccountSessionTarget), QStringLiteral("LastMusicPlayer/AccountSession/v1"));
    QCOMPARE(QString(SecretStore::RetiredApiKeyTarget), QStringLiteral("LastMusicPlayer/ProviderApiKey/v1"));
}

void SecretStoreTest::readWriteRemoveTheSession()
{
    FakeCredentialStore credentials;
    SecretStore secrets(credentials);

    QVERIFY(secrets.writeAccountSession(QStringLiteral("account-session")));
    QCOMPARE(valueOf(secrets.readAccountSession()), QStringLiteral("account-session"));
    QCOMPARE(credentials.lastWriteTarget, QString(SecretStore::AccountSessionTarget));

    QVERIFY(secrets.removeAccountSession());
    QCOMPARE(credentials.lastRemoveTarget, QString(SecretStore::AccountSessionTarget));
    QCOMPARE(valueOf(secrets.readAccountSession()), QStringLiteral("<none>"));
    // Removing what is not there succeeds.
    QVERIFY(secrets.removeAccountSession());
}

void SecretStoreTest::theRetiredApiKeyIsRemovedAlone()
{
    FakeCredentialStore credentials;
    SecretStore secrets(credentials);
    credentials.values.insert(QString(SecretStore::RetiredApiKeyTarget), QStringLiteral("old-key"));
    QVERIFY(secrets.writeAccountSession(QStringLiteral("account-session")));

    QVERIFY(secrets.removeRetiredApiKey());
    QVERIFY(!credentials.values.contains(QString(SecretStore::RetiredApiKeyTarget)));
    QCOMPARE(valueOf(secrets.readAccountSession()), QStringLiteral("account-session"));
}

void SecretStoreTest::conditionalRemovalKeepsAReplacedSession()
{
    FakeCredentialStore credentials;
    SecretStore secrets(credentials);
    QVERIFY(secrets.writeAccountSession(QStringLiteral("account-session")));

    const Result<CredentialRemoval> different =
        secrets.removeAccountSessionIfMatches(QStringLiteral("different-session"));
    QVERIFY(different);
    QCOMPARE(different.value(), CredentialRemoval::Mismatch);
    QCOMPARE(valueOf(secrets.readAccountSession()), QStringLiteral("account-session"));

    const Result<CredentialRemoval> matching = secrets.removeAccountSessionIfMatches(QStringLiteral("account-session"));
    QVERIFY(matching);
    QCOMPARE(matching.value(), CredentialRemoval::Removed);
    QCOMPARE(credentials.lastRemoveTarget, QString(SecretStore::AccountSessionTarget));

    const Result<CredentialRemoval> again = secrets.removeAccountSessionIfMatches(QStringLiteral("account-session"));
    QVERIFY(again);
    QCOMPARE(again.value(), CredentialRemoval::NotFound);

    QVERIFY(secrets.writeAccountSession(QStringLiteral("delete-failure")));
    credentials.failRemove = true;
    const Result<CredentialRemoval> failed = secrets.removeAccountSessionIfMatches(QStringLiteral("delete-failure"));
    QVERIFY(!failed);
    QCOMPARE(failed.failure().kind, FailureKind::Storage);
    QCOMPARE(valueOf(secrets.readAccountSession()), QStringLiteral("delete-failure"));
    QVERIFY(!secrets.removeAccountSession());
    QCOMPARE(valueOf(secrets.readAccountSession()), QStringLiteral("delete-failure"));
}

void SecretStoreTest::emptyExpectedSessionNeverMatches()
{
    FakeCredentialStore credentials;
    SecretStore secrets(credentials);
    QVERIFY(secrets.writeAccountSession(QStringLiteral("account-session")));

    const Result<CredentialRemoval> result = secrets.removeAccountSessionIfMatches(QString());
    QVERIFY(result);
    QCOMPARE(result.value(), CredentialRemoval::Mismatch);
    QCOMPARE(credentials.conditionalRemoveCount, 0);
    QCOMPARE(valueOf(secrets.readAccountSession()), QStringLiteral("account-session"));
}

QTEST_GUILESS_MAIN(SecretStoreTest)
#include "tst_secret_store.moc"
