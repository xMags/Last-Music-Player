#include <QTest>

#include "core/addon/AddonContract.h"
#include "core/addon/AddonSongMatch.h"

using lmp::core::Track;
using lmp::core::addon::AddonAbilities;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddonSong;
using lmp::core::addon::PlaysAnySong;

// What the app sends to and reads from an addon, and which songs it takes.
class AddonSongsTest : public QObject {
    Q_OBJECT

private slots:
    void addressesAreHomeOrSecure_data();
    void addressesAreHomeOrSecure();
    void linksHoldAnAddressAndAKey_data();
    void linksHoldAnAddressAndAKey();
    void readsAManifest();
    void someAbilitiesNeedAnother_data();
    void someAbilitiesNeedAnother();
    void logosComeFromTheAddonOrOverHttps_data();
    void logosComeFromTheAddonOrOverHttps();
    void readsSongsAndSkipsBrokenOnes();
    void onlyTheSameRecordingMatches_data();
    void onlyTheSameRecordingMatches();
    void anyMainArtistMatches_data();
    void anyMainArtistMatches();
};

void AddonSongsTest::addressesAreHomeOrSecure_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("address");
    QTest::newRow("this PC") << "http://127.0.0.1:4680/" << "http://127.0.0.1:4680";
    QTest::newRow("no scheme at home") << " 192.168.1.5:4680 " << "http://192.168.1.5:4680";
    QTest::newRow("no scheme elsewhere") << "addon.example.test" << "https://addon.example.test";
    QTest::newRow("under a path") << "https://example.test/addon//" << "https://example.test/addon";
    QTest::newRow("plain http elsewhere") << "http://addon.example.test" << "";
    QTest::newRow("password") << "https://me:secret@example.test" << "";
    QTest::newRow("query") << "https://example.test?a=b" << "";
    QTest::newRow("other scheme") << "ftp://127.0.0.1" << "";
    QTest::newRow("nothing") << "  / " << "";
}

void AddonSongsTest::addressesAreHomeOrSecure()
{
    QFETCH(const QString, typed);
    QFETCH(const QString, address);
    QCOMPARE(lmp::core::addon::addonAddress(typed).value_or(QString()), address);
}

void AddonSongsTest::linksHoldAnAddressAndAKey_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("withoutKey");
    QTest::addColumn<QString>("address");
    QTest::addColumn<QString>("key");
    QTest::newRow("this PC") << " http://127.0.0.1:4680/KEY/manifest.json " << "http://127.0.0.1:4680/KEY"
                             << "http://127.0.0.1:4680" << "KEY";
    QTest::newRow("no scheme") << "addon.example.test/KEY/manifest.json" << "https://addon.example.test/KEY"
                               << "https://addon.example.test" << "KEY";
    QTest::newRow("under a path") << "https://example.test/addon/KEY/manifest.json" << "https://example.test/addon/KEY"
                                  << "https://example.test/addon" << "KEY";
    QTest::newRow("encoded key") << "https://example.test/a%2Fb/manifest.json" << "https://example.test/a%2Fb"
                                 << "https://example.test" << "a/b";
    QTest::newRow("no key") << "https://example.test/manifest.json" << "https://example.test" << "" << "";
    QTest::newRow("empty key") << "https://example.test//manifest.json" << "https://example.test" << "" << "";
    QTest::newRow("plain http elsewhere") << "http://example.test/KEY/manifest.json" << "" << "" << "";
    QTest::newRow("only an address") << "https://example.test/addon" << "" << "" << "";
    QTest::newRow("only the ending") << "/manifest.json" << "" << "" << "";
}

void AddonSongsTest::linksHoldAnAddressAndAKey()
{
    QFETCH(const QString, typed);
    QFETCH(const QString, withoutKey);
    QFETCH(const QString, address);
    QFETCH(const QString, key);
    const auto link = lmp::core::addon::addonLink(typed);
    QCOMPARE(link.has_value(), !withoutKey.isEmpty());
    if (link) {
        QCOMPARE(link->addressWithoutKey, withoutKey);
        QCOMPARE(link->address, address);
        QCOMPARE(link->key, key);
    }
}

void AddonSongsTest::readsAManifest()
{
    const QString address = QStringLiteral("https://addon.example.test");
    const auto manifest = lmp::core::addon::parseManifest(
        R"({"name":" Some  addon ","contract":1,"capabilities":["match","prepare","stream"]})", address);
    QVERIFY(manifest.has_value());
    QCOMPARE(manifest->name, QStringLiteral("Some addon"));
    QCOMPARE(manifest->contract, 1);
    QVERIFY(manifest->worksHere());
    QVERIFY(manifest->needsKey);
    QCOMPARE(manifest->abilities, PlaysAnySong | AddonAbility::Prepare);
    QVERIFY(manifest->logoUrl.isEmpty());

    const auto parse = [&address](const QByteArray& body) { return lmp::core::addon::parseManifest(body, address); };
    QCOMPARE(parse(R"({"contract":1,"capabilities":["match","stream","home"]})")->abilities,
             PlaysAnySong | AddonAbility::HomeRows);
    QVERIFY(!parse(R"({"contract":1,"capabilities":["home"],"needsKey":false})")->needsKey);
    QVERIFY(!parse("<html></html>").has_value());
}

void AddonSongsTest::someAbilitiesNeedAnother_data()
{
    QTest::addColumn<QByteArray>("names");
    QTest::addColumn<AddonAbilities>("abilities");
    QTest::addColumn<bool>("works");
    QTest::newRow("live radio") << QByteArray(R"("stations","stream")")
                                << (AddonAbility::Stations | AddonAbility::Stream) << true;
    QTest::newRow("radio without sound") << QByteArray(R"("stations")") << AddonAbilities() << false;
    QTest::newRow("a list of podcasts") << QByteArray(R"("podcasts","lyrics")")
                                        << AddonAbilities(AddonAbility::Lyrics) << true;
    QTest::newRow("only lyrics") << QByteArray(R"("lyrics")") << AddonAbilities(AddonAbility::Lyrics) << true;
    QTest::newRow("moods without pages") << QByteArray(R"("home","moods")") << AddonAbilities(AddonAbility::HomeRows)
                                         << true;
    QTest::newRow("only additions") << QByteArray(R"("stream","prepare","download","skips")")
                                    << (AddonAbility::Stream | AddonAbility::Prepare | AddonAbility::Download
                                        | AddonAbility::Skips)
                                    << false;
    QTest::newRow("nothing known") << QByteArray(R"("later")") << AddonAbilities() << false;
}

void AddonSongsTest::someAbilitiesNeedAnother()
{
    QFETCH(const QByteArray, names);
    QFETCH(const AddonAbilities, abilities);
    QFETCH(const bool, works);
    const auto manifest = lmp::core::addon::parseManifest(R"({"contract":1,"capabilities":[)" + names + "]}",
                                                          QStringLiteral("https://addon.example.test"));
    QVERIFY(manifest.has_value());
    QCOMPARE(manifest->abilities, abilities);
    QCOMPARE(manifest->worksHere(), works);
}

void AddonSongsTest::logosComeFromTheAddonOrOverHttps_data()
{
    QTest::addColumn<QByteArray>("logo");
    QTest::addColumn<QString>("url");

    const QString none;
    QTest::newRow("path") << QByteArray(R"("/logo.svg?v=2")") << "http://192.168.1.5:4680/addon/logo.svg?v=2";
    QTest::newRow("own host") << QByteArray(R"("http://192.168.1.5:4680/a.png")") << "http://192.168.1.5:4680/a.png";
    QTest::newRow("secure") << QByteArray(R"("https://pictures.example.test/a.png")")
                            << "https://pictures.example.test/a.png";
    QTest::newRow("stays on the addon") << QByteArray(R"("//elsewhere.example.test/a.png")")
                                        << "http://192.168.1.5:4680/addon//elsewhere.example.test/a.png";
    QTest::newRow("another port") << QByteArray(R"("http://192.168.1.5:81/a.png")") << none;
    QTest::newRow("plain http elsewhere") << QByteArray(R"("http://pictures.example.test/a.png")") << none;
    QTest::newRow("a file") << QByteArray(R"("file:///C:/a.png")") << none;
    QTest::newRow("no leading slash") << QByteArray(R"("logo.svg")") << none;
    QTest::newRow("with a password") << QByteArray(R"("https://a:b@pictures.example.test/a.png")") << none;
    QTest::newRow("too long") << '"' + QByteArray("/").leftJustified(3000, 'a') + '"' << none;
    QTest::newRow("not text") << QByteArray("5") << none;
}

void AddonSongsTest::logosComeFromTheAddonOrOverHttps()
{
    QFETCH(const QByteArray, logo);
    QFETCH(const QString, url);
    const auto manifest = lmp::core::addon::parseManifest(
        R"({"contract":1,"capabilities":["match","stream"],"logo":)" + logo + "}",
        QStringLiteral("http://192.168.1.5:4680/addon"));
    QVERIFY(manifest.has_value());
    QCOMPARE(manifest->logoUrl, url);
}

void AddonSongsTest::readsSongsAndSkipsBrokenOnes()
{
    const auto songs = lmp::core::addon::parseSongs(
        R"({"candidates":[{"id":"","title":"No id"},{"id":"a","title":"Song","artist":"Artist","durationMs":1000},7]})");
    QVERIFY(songs.has_value());
    QCOMPARE(songs->size(), 1);
    QCOMPARE(songs->first().durationMs, 1000);
    QVERIFY(lmp::core::addon::parseSongs(R"({"candidates":[]})")->isEmpty());
    QVERIFY(!lmp::core::addon::parseSongs("{}").has_value());
}

void AddonSongsTest::onlyTheSameRecordingMatches_data()
{
    QTest::addColumn<QString>("wantedTitle");
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("artist");
    QTest::addColumn<int>("seconds");
    QTest::addColumn<bool>("matches");
    QTest::newRow("same") << "Blue Sky" << "Blue Sky" << "Example Artist" << 200 << true;
    QTest::newRow("upload title") << "Blue Sky" << "Example Artist - Blue Sky (Official Video)" << "ExampleArtistVEVO"
                                  << 204 << true;
    QTest::newRow("length not known") << "Blue Sky" << "Blue Sky" << "Example Artist" << 0 << true;
    QTest::newRow("other length") << "Blue Sky" << "Blue Sky" << "Example Artist" << 260 << false;
    QTest::newRow("other artist") << "Blue Sky" << "Blue Sky" << "Somebody Else" << 200 << false;
    QTest::newRow("other song") << "Blue Sky" << "Red Sky" << "Example Artist" << 200 << false;
    QTest::newRow("longer name") << "Blue" << "Blue Sky" << "Example Artist" << 0 << false;
    QTest::newRow("quoted, with a word more") << "Blue Sky" << "Example Artist 'Blue Sky' Clip" << "A Label" << 203 << true;
    QTest::newRow("sound track note") << "Blue Sky" << "Blue Sky (From \"Film\") MV" << "Example Artist" << 0 << true;
    QTest::newRow("credits behind a bar") << "Blue Sky" << "Blue Sky | Some Film | Example Artist" << "A Label" << 0 << true;
    QTest::newRow("edited") << "Blue Sky" << "Blue Sky (Radio Edit)" << "Example Artist" << 0 << false;
    QTest::newRow("live") << "Blue Sky" << "Blue Sky (Live)" << "Example Artist" << 200 << false;
    QTest::newRow("cover") << "Blue Sky" << "Example Artist - Blue Sky (Cover)" << "Somebody Else" << 200 << false;
    QTest::newRow("live wanted") << "Blue Sky (Live)" << "Blue Sky [Live]" << "Example Artist" << 200 << true;
    QTest::newRow("studio for live") << "Blue Sky (Live)" << "Blue Sky" << "Example Artist" << 200 << false;
}

void AddonSongsTest::onlyTheSameRecordingMatches()
{
    QFETCH(const QString, wantedTitle);
    QFETCH(const QString, title);
    QFETCH(const QString, artist);
    QFETCH(const int, seconds);
    QFETCH(const bool, matches);
    Track wanted;
    wanted.title = wantedTitle;
    wanted.artist = QStringLiteral("Example Artist");
    wanted.durationSeconds = 200;
    const AddonSong song{QStringLiteral("id"), title, artist, seconds * 1000};
    QCOMPARE(!lmp::core::addon::matchingSongs(wanted, {song}).isEmpty(), matches);
}

void AddonSongsTest::anyMainArtistMatches_data()
{
    QTest::addColumn<QString>("wantedArtist");
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("artist");
    QTest::addColumn<bool>("matches");
    QTest::newRow("only the second") << "First Singer & Second Singer" << "BLUE SKY" << "Second Singer" << true;
    QTest::newRow("other order") << "First Singer & Second Singer" << "Blue Sky" << "Second Singer, First Singer" << true;
    QTest::newRow("the second beside another") << "First Singer, Second Singer" << "Blue Sky" << "A Composer x Second Singer"
                                               << true;
    QTest::newRow("only a guest") << "First Singer feat. A Guest" << "Blue Sky" << "A Guest" << false;
    QTest::newRow("part of another name") << "Earth, Wind & Fire" << "Blue Sky" << "Example Fire" << false;
    QTest::newRow("somebody else") << "First Singer & Second Singer" << "Blue Sky" << "Somebody Else" << false;
    QTest::newRow("other words") << "First Singer & Second Singer" << "Blue Sky Again" << "Second Singer" << false;
}

void AddonSongsTest::anyMainArtistMatches()
{
    QFETCH(const QString, wantedArtist);
    QFETCH(const QString, title);
    QFETCH(const QString, artist);
    QFETCH(const bool, matches);
    Track wanted;
    wanted.title = QStringLiteral("Blue Sky");
    wanted.artist = wantedArtist;
    const AddonSong song{QStringLiteral("id"), title, artist, 342000};
    QCOMPARE(!lmp::core::addon::matchingSongs(wanted, {song}).isEmpty(), matches);
}

QTEST_GUILESS_MAIN(AddonSongsTest)
#include "tst_addon_songs.moc"
