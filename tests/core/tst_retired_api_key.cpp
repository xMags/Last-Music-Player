#include <QDir>
#include <QFile>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include "FakeCredentialStore.h"
#include "core/account/SecretStore.h"
#include "core/app/RetiredApiKey.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

using lmp::core::SettingsStore;
using lmp::core::account::SecretStore;
using lmp::test::FakeCredentialStore;
namespace keys = lmp::core::settings::keys;

namespace {

// The data of an earlier version that used a music server with an API key.
struct EarlierVersion {
    EarlierVersion()
    {
        credentials.values.insert(QString(SecretStore::RetiredApiKeyTarget), QStringLiteral("old-key"));
        credentials.values.insert(QString(SecretStore::AccountSessionTarget), QStringLiteral("account-session"));
        settings.setString(keys::ProviderApiKey, QStringLiteral("older-key"));
        settings.setString(keys::ProviderBaseUrl, QStringLiteral("https://music.example.test"));
        settings.setString(keys::MusicLibraryPath, QStringLiteral("C:/Music"));
        QFile song(QDir(songFolder).filePath(QStringLiteral("song.0.1.mp3")));
        ready = QDir().mkpath(songFolder) && song.open(QIODevice::WriteOnly) && song.write("audio") > 0;
    }

    void removeRetired() { lmp::core::removeRetiredApiKey(secrets, settings, songFolder); }

    [[nodiscard]] QByteArray settingsFile() const
    {
        QFile file(folder.filePath(QStringLiteral("Settings.json")));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    QTemporaryDir folder;
    QString songFolder = folder.filePath(QStringLiteral("stream-cache"));
    FakeCredentialStore credentials;
    SettingsStore settings{folder.filePath(QStringLiteral("Settings.json"))};
    SecretStore secrets{credentials};
    bool ready = false;
};

} // namespace

// The clean-up of the API key connection earlier versions had.
class RetiredApiKeyTest : public QObject {
    Q_OBJECT

private slots:
    void removesTheKeyTheAddressAndTheSongs();
    void aFreshInstallHasNothingToRemove();
    void whatFailedIsRemovedAtTheNextStart();
};

void RetiredApiKeyTest::removesTheKeyTheAddressAndTheSongs()
{
    EarlierVersion earlier;
    QVERIFY(earlier.ready);
    earlier.removeRetired();

    QVERIFY(!earlier.credentials.values.contains(QString(SecretStore::RetiredApiKeyTarget)));
    QVERIFY(!QDir(earlier.songFolder).exists());
    const QByteArray saved = earlier.settingsFile();
    QVERIFY(!saved.contains("older-key"));
    QVERIFY(!saved.contains("music.example.test"));

    // Everything else stays.
    QCOMPARE(earlier.credentials.values.value(QString(SecretStore::AccountSessionTarget)),
             QStringLiteral("account-session"));
    QCOMPARE(earlier.settings.string(keys::MusicLibraryPath), QStringLiteral("C:/Music"));
}

void RetiredApiKeyTest::aFreshInstallHasNothingToRemove()
{
    QTemporaryDir folder;
    FakeCredentialStore credentials;
    SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
    SecretStore secrets(credentials);
    lmp::core::removeRetiredApiKey(secrets, settings, folder.filePath(QStringLiteral("stream-cache")));
    QVERIFY(!QDir(folder.filePath(QStringLiteral("stream-cache"))).exists());
    QCOMPARE(credentials.writeCount, 0);
}

void RetiredApiKeyTest::whatFailedIsRemovedAtTheNextStart()
{
    EarlierVersion earlier;
    QVERIFY(earlier.ready);
    earlier.credentials.failRemove = true;
    QTest::ignoreMessage(QtWarningMsg, "some of the old API key connection could not be removed");
    earlier.removeRetired();
    QVERIFY(earlier.credentials.values.contains(QString(SecretStore::RetiredApiKeyTarget)));
    // One part failing does not keep the others.
    QVERIFY(!earlier.settings.contains(keys::ProviderApiKey));
    QVERIFY(!QDir(earlier.songFolder).exists());

    earlier.credentials.failRemove = false;
    earlier.removeRetired();
    QVERIFY(!earlier.credentials.values.contains(QString(SecretStore::RetiredApiKeyTarget)));
}

QTEST_GUILESS_MAIN(RetiredApiKeyTest)
#include "tst_retired_api_key.moc"
