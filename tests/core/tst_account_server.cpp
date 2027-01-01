#include <QByteArray>
#include <QFuture>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QUrlQuery>

#include <optional>

#include "AccountSessionFixture.h"
#include "core/account/AccountServer.h"
#include "core/account/AccountUrlPolicy.h"
#include "core/mode/Capabilities.h"
#include "core/net/RemoteUrlPolicy.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::account::AccountMediaScope;
using lmp::core::account::AccountServer;
using lmp::core::account::AccountSessionState;
using lmp::core::account::LoopbackHttp;
using lmp::core::account::accountServerAddressFromTyped;
using lmp::core::account::AccountServerAddress;
using lmp::core::account::deserializeAccountServer;
using lmp::core::account::isTrustedAccountMediaUrl;
using lmp::core::account::parseAccountServer;
using lmp::core::account::scopedOwnerId;
using lmp::core::account::serializeAccountServer;
using lmp::core::mode::Capabilities;
using lmp::core::mode::CapabilityInputs;
using lmp::core::mode::ModeConditions;
using lmp::core::mode::SourceMode;
using lmp::test::AccountSessionFixture;
using lmp::test::FakeHttpTransport;

namespace {

const QString kHome = QStringLiteral("http://192.168.1.20:4810");

[[nodiscard]] AccountServer homeServer(QStringList features = {})
{
    AccountServer server;
    server.origin = kHome;
    server.name = QStringLiteral("Home Media");
    server.browserSignIn = true;
    server.passwordSignIn = true;
    server.features = std::move(features);
    return server;
}

[[nodiscard]] QString streamLink(const QString& origin, qint64 expiresAtMs, const QString& extra = {})
{
    return origin + QStringLiteral("/v1/stream/abc?media_token=stream.") + QString::number(expiresAtMs)
        + QStringLiteral(".sig") + extra;
}

[[nodiscard]] Capabilities accountCapabilities(std::optional<QStringList> features)
{
    CapabilityInputs inputs;
    inputs.mode = SourceMode::Account;
    inputs.conditions = ModeConditions{true, AccountSessionState::Validated};
    inputs.accountServerFeatures = std::move(features);
    inputs.connectivity = {true, false};
    return Capabilities::compute(inputs);
}

template <typename T>
[[nodiscard]] std::optional<T> waitFor(QFuture<T> future)
{
    if (!QTest::qWaitFor([&future] { return future.isFinished(); }, 5000)) {
        return std::nullopt;
    }
    return future.result();
}

} // namespace

// An account server the user chose by address: reading the address and the
// server's description, keeping its accounts apart, its local-network
// streams, the features it offers, and signing in to it.
class AccountServerTest : public QObject {
    Q_OBJECT

private slots:
    void typedAddresses_data();
    void typedAddresses();
    void localNetworkHosts();
    void readsTheDescription();
    void refusesBadDescriptions();
    void keepsTheChoiceInSettingsForm();
    void scopesOwnersToTheServer();
    void streamsFromTheLocalNetworkOnlyWhenChosen();
    void featuresGateTheAccountRows();
    void clientFollowsTheChosenServer();
    void passwordSignInScopesTheOwner();
    void browserSignInOpensATypedAddress();
    void readsAnOAuthSignIn();
    void signsInWithOAuthAndTradesForASession();
};

void AccountServerTest::typedAddresses_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("origin");
    QTest::addColumn<QString>("path");
    QTest::newRow("home server") << QStringLiteral(" 192.168.1.20:4810 ") << kHome << QString();
    QTest::newRow("trailing slash") << QStringLiteral("http://192.168.1.20:4810/") << kHome << QString();
    QTest::newRow("machine name") << QStringLiteral("nas:4810") << QStringLiteral("http://nas:4810") << QString();
    QTest::newRow("mesh network") << QStringLiteral("100.86.1.2") << QStringLiteral("http://100.86.1.2") << QString();
    QTest::newRow("public name") << QStringLiteral("music.example.com") << QStringLiteral("https://music.example.com") << QString();
    QTest::newRow("public https") << QStringLiteral("https://music.example.com:8443")
                                  << QStringLiteral("https://music.example.com:8443") << QString();
    QTest::newRow("public http") << QStringLiteral("http://music.example.com") << QString() << QString();
    QTest::newRow("path") << QStringLiteral("media.example.com/music") << QStringLiteral("https://media.example.com")
                          << QStringLiteral("/music");
    QTest::newRow("path with a slash") << QStringLiteral("http://192.168.1.20:4810/music/") << kHome << QStringLiteral("/music");
    QTest::newRow("path on public http") << QStringLiteral("http://music.example.com/music") << QString() << QString();
    QTest::newRow("path that climbs") << QStringLiteral("https://music.example.com/a/../b") << QString() << QString();
    QTest::newRow("escaped path") << QStringLiteral("https://music.example.com/a%2fb") << QString() << QString();
    QTest::newRow("path and query") << QStringLiteral("https://music.example.com/music?a=b") << QString() << QString();
    QTest::newRow("query") << QStringLiteral("https://music.example.com/?a=b") << QString() << QString();
    QTest::newRow("user info") << QStringLiteral("https://me:pw@music.example.com") << QString() << QString();
    QTest::newRow("other scheme") << QStringLiteral("ftp://192.168.1.20") << QString() << QString();
    QTest::newRow("empty") << QStringLiteral("  ") << QString() << QString();
}

void AccountServerTest::typedAddresses()
{
    QFETCH(QString, typed);
    QFETCH(QString, origin);
    QFETCH(QString, path);
    const std::optional<AccountServerAddress> address = accountServerAddressFromTyped(typed);
    QCOMPARE(address.has_value(), !origin.isEmpty());
    if (address) {
        QCOMPARE(address->origin, origin);
        QCOMPARE(address->path, path);
    }
}

void AccountServerTest::localNetworkHosts()
{
    using lmp::core::net::isLocalNetworkHost;
    QVERIFY(isLocalNetworkHost(u"127.0.0.1"));
    QVERIFY(isLocalNetworkHost(u"10.1.2.3"));
    QVERIFY(isLocalNetworkHost(u"172.20.0.1"));
    QVERIFY(isLocalNetworkHost(u"192.168.0.10"));
    QVERIFY(isLocalNetworkHost(u"169.254.1.1"));
    QVERIFY(isLocalNetworkHost(u"100.100.1.1"));
    QVERIFY(isLocalNetworkHost(u"fd12::1"));
    QVERIFY(isLocalNetworkHost(u"fe80::1"));
    QVERIFY(isLocalNetworkHost(u"nas"));
    QVERIFY(isLocalNetworkHost(u"Media.Local"));
    QVERIFY(isLocalNetworkHost(u"box.home.arpa"));
    QVERIFY(!isLocalNetworkHost(u"172.32.0.1"));
    QVERIFY(!isLocalNetworkHost(u"100.128.0.1"));
    QVERIFY(!isLocalNetworkHost(u"8.8.8.8"));
    QVERIFY(!isLocalNetworkHost(u"2001:db8::1"));
    QVERIFY(!isLocalNetworkHost(u"music.example.com"));
    QVERIFY(!isLocalNetworkHost(QStringView()));
}

void AccountServerTest::readsTheDescription()
{
    const std::optional<AccountServer> server = parseAccountServer(
        R"({"name":" Home Media ","signIn":{"browser":true,"password":false},
            "features":["search","lyrics","search","teleport","search-groups"]})",
        kHome + QStringLiteral("/"));
    QVERIFY(server.has_value());
    QCOMPARE(server->origin, kHome);
    QCOMPARE(server->name, QStringLiteral("Home Media"));
    QVERIFY(server->browserSignIn);
    QVERIFY(!server->passwordSignIn);
    QCOMPARE(server->features,
             (QStringList{QStringLiteral("search"), QStringLiteral("lyrics"), QStringLiteral("search-groups")}));

    const std::optional<AccountServer> bare =
        parseAccountServer(R"({"name":"Box","signIn":{"password":true}})", kHome);
    QVERIFY(bare.has_value());
    QVERIFY(bare->features.isEmpty());
}

void AccountServerTest::refusesBadDescriptions()
{
    const auto parses = [](const QByteArray& body, const QString& origin = kHome) {
        return parseAccountServer(body, origin).has_value();
    };
    QVERIFY(!parses(R"({"name":"Box","signIn":{}})"));
    QVERIFY(!parses(R"({"name":"Box"})"));
    QVERIFY(!parses(R"({"signIn":{"browser":true}})"));
    QVERIFY(!parses(R"({"name":"  ","signIn":{"browser":true}})"));
    QVERIFY(!parses(R"({"name":"a\u0007b","signIn":{"browser":true}})"));
    QVERIFY(!parses("{\"name\":\"" + QByteArray(81, 'a') + "\",\"signIn\":{\"browser\":true}}"));
    QVERIFY(!parses(R"({"name":"Box","signIn":{"browser":true},"features":[7]})"));
    QVERIFY(!parses(R"({"name":"Box","signIn":{"browser":true},"features":"search"})"));
    QVERIFY(!parses("[]"));
    QVERIFY(!parses("not json"));
    QVERIFY(!parses(R"({"name":"Box","signIn":{"browser":true}})", QStringLiteral("http://music.example.com")));
}

void AccountServerTest::keepsTheChoiceInSettingsForm()
{
    const AccountServer server = homeServer({QStringLiteral("search")});
    const std::optional<AccountServer> back = deserializeAccountServer(serializeAccountServer(server));
    QVERIFY(back.has_value());
    QCOMPARE(*back, server);

    // A stored origin that is not in its normal form, or not allowed, is refused.
    QJsonObject object = QJsonDocument::fromJson(serializeAccountServer(server).toUtf8()).object();
    object.insert(QStringLiteral("origin"), kHome + QStringLiteral("/"));
    QVERIFY(!deserializeAccountServer(QString::fromUtf8(QJsonDocument(object).toJson())).has_value());
    object.insert(QStringLiteral("origin"), QStringLiteral("http://music.example.com"));
    QVERIFY(!deserializeAccountServer(QString::fromUtf8(QJsonDocument(object).toJson())).has_value());
    QVERIFY(!deserializeAccountServer(QStringLiteral("junk")).has_value());
}

void AccountServerTest::scopesOwnersToTheServer()
{
    const QString owner = scopedOwnerId(kHome, QStringLiteral("abc"));
    QVERIFY(owner.startsWith(QStringLiteral("srv-")));
    QVERIFY(owner.endsWith(QStringLiteral(":abc")));
    QCOMPARE(scopedOwnerId(kHome, QStringLiteral("abc")), owner);
    QVERIFY(scopedOwnerId(QStringLiteral("http://192.168.1.21:4810"), QStringLiteral("abc")) != owner);
    QVERIFY(scopedOwnerId(kHome, QString(240, QLatin1Char('a'))).isEmpty());
    QVERIFY(scopedOwnerId(kHome, QString()).isEmpty());
}

void AccountServerTest::streamsFromTheLocalNetworkOnlyWhenChosen()
{
    const qint64 now = 1'000'000;
    const qint64 later = now + 3'600'000;
    QVERIFY(isTrustedAccountMediaUrl(streamLink(kHome, later), kHome, AccountMediaScope::Stream, now,
                                     LoopbackHttp::LocalNetwork));
    // The built-in rules never accept http off this machine.
    QVERIFY(!isTrustedAccountMediaUrl(streamLink(kHome, later), kHome, AccountMediaScope::Stream, now,
                                      LoopbackHttp::Allowed));
    // Another host, a public http host, an old token or a credential field.
    QVERIFY(!isTrustedAccountMediaUrl(streamLink(QStringLiteral("http://192.168.1.21:4810"), later), kHome,
                                      AccountMediaScope::Stream, now, LoopbackHttp::LocalNetwork));
    QVERIFY(!isTrustedAccountMediaUrl(streamLink(QStringLiteral("http://music.example.com"), later),
                                      QStringLiteral("http://music.example.com"), AccountMediaScope::Stream, now,
                                      LoopbackHttp::LocalNetwork));
    QVERIFY(!isTrustedAccountMediaUrl(streamLink(kHome, now + 1000), kHome, AccountMediaScope::Stream, now,
                                      LoopbackHttp::LocalNetwork));
    QVERIFY(!isTrustedAccountMediaUrl(streamLink(kHome, later, QStringLiteral("&access_token=x")), kHome,
                                      AccountMediaScope::Stream, now, LoopbackHttp::LocalNetwork));
}

void AccountServerTest::featuresGateTheAccountRows()
{
    const Capabilities builtIn = accountCapabilities(std::nullopt);
    QVERIFY(builtIn.browseCatalogue && builtIn.createShareLinks && builtIn.controlOtherDevices
            && builtIn.followArtistsOnServer && builtIn.showLyrics && builtIn.importFromLink);

    const Capabilities core = accountCapabilities(QStringList{});
    QVERIFY(core.syncLibrary && core.likeOnServer && core.recordServerHistory && core.editServerPlaylists);
    QVERIFY(core.streamRemoteSongs && core.downloadSongs && core.showAccountProfile);
    QVERIFY(!core.searchOnline && !core.playRadio);
    QVERIFY(!core.browseCatalogue && !core.chooseRegion && !core.showCatalogueHome);
    QVERIFY(!core.openOnlineArtistPages && !core.openOnlineAlbumPages);
    QVERIFY(!core.showLyrics && !core.importFromLink && !core.createShareLinks);
    QVERIFY(!core.followArtistsOnServer && !core.browseServerArtistList && !core.controlOtherDevices);

    const Capabilities withSearch = accountCapabilities(QStringList{QStringLiteral("search"), QStringLiteral("lyrics")});
    QVERIFY(withSearch.searchOnline && withSearch.playRadio && withSearch.showLyrics);
    QVERIFY(!withSearch.browseCatalogue && !withSearch.createShareLinks);

    const Capabilities withCatalog = accountCapabilities(QStringList{QStringLiteral("catalog")});
    QVERIFY(withCatalog.browseCatalogue && withCatalog.showCatalogueHome && withCatalog.searchOnline);
    QVERIFY(!withCatalog.chooseRegion);

    // Podcasts and stations: the built-in service has its own, a chosen server
    // only what it lists. The rest only a chosen server can have.
    const Capabilities linked = accountCapabilities(QStringList{
        QStringLiteral("podcasts"), QStringLiteral("stations"), QStringLiteral("skips"), QStringLiteral("countries")});
    QVERIFY(linked.playPodcasts && linked.playStations && linked.skipTalking && linked.serverTakesCountry);
    for (const Capabilities& without : {core, withCatalog}) {
        QVERIFY(!without.playPodcasts && !without.skipTalking && !without.serverTakesCountry);
    }
    QVERIFY(builtIn.playPodcasts && builtIn.playStations);
    QVERIFY(!builtIn.playRadiometa && !builtIn.skipTalking && !builtIn.serverTakesCountry);
}

void AccountServerTest::clientFollowsTheChosenServer()
{
    AccountSessionFixture fixture;
    const QString builtIn = fixture.client.baseOrigin();
    QVERIFY(!builtIn.isEmpty());

    fixture.client.setServer(homeServer());
    QCOMPARE(fixture.client.baseOrigin(), kHome);
    QCOMPARE(fixture.client.mediaTrust().origin, kHome);
    QVERIFY(!fixture.client.managementUrl().isValid());
    QCOMPARE(fixture.client.mediaTrust().httpRule, LoopbackHttp::LocalNetwork);

    fixture.transport.script(QStringLiteral("/v1/server"),
                             FakeHttpTransport::ok(R"({"name":"Home Media","signIn":{"browser":true}})"));
    const std::optional<Result<AccountServer>> described =
        waitFor(fixture.client.describeServer({.origin = QStringLiteral("http://192.168.1.30:4810"), .path = {}}));
    QVERIFY(described.has_value() && described->isOk());
    QCOMPARE(described->value().origin, QStringLiteral("http://192.168.1.30:4810"));
    QCOMPARE(fixture.transport.requests.last().url.toString(), QStringLiteral("http://192.168.1.30:4810/v1/server"));
    QVERIFY(fixture.transport.requests.last().header("Authorization").isEmpty());

    // An address with a path: described there, and the same server as without it.
    fixture.transport.script(QStringLiteral("/music/v1/server"),
                             FakeHttpTransport::ok(R"({"name":"Home Media","signIn":{"browser":true}})"));
    const std::optional<Result<AccountServer>> underPath = waitFor(
        fixture.client.describeServer({.origin = QStringLiteral("http://192.168.1.30:4810"), .path = QStringLiteral("/music")}));
    QVERIFY(underPath.has_value() && underPath->isOk());
    QCOMPARE(fixture.transport.requests.last().url.toString(), QStringLiteral("http://192.168.1.30:4810/music/v1/server"));
    QCOMPARE(underPath->value(), described->value());

    fixture.client.setServer(std::nullopt);
    QCOMPARE(fixture.client.baseOrigin(), builtIn);
}

void AccountServerTest::passwordSignInScopesTheOwner()
{
    AccountSessionFixture fixture;
    // Only a server that offers it.
    const std::optional<Result<void>> refused =
        waitFor(fixture.service.beginPasswordSignIn(QStringLiteral("Dev"), QStringLiteral("pw")));
    QVERIFY(refused.has_value() && !refused->isOk());

    fixture.client.setServer(homeServer());
    fixture.transport.script(QStringLiteral("/v1/auth/password"), AccountSessionFixture::tokenAnswer(QStringLiteral("bearer-1")));
    fixture.transport.script(lmp::test::kProfilePath, AccountSessionFixture::profileAnswer(QStringLiteral("owner-1")));
    const std::optional<Result<void>> result =
        waitFor(fixture.service.beginPasswordSignIn(QStringLiteral("Dev"), QStringLiteral("secret pw")));
    QVERIFY(result.has_value());
    QVERIFY(result->isOk());
    QCOMPARE(fixture.service.state(), AccountSessionState::Validated);
    QCOMPARE(fixture.service.profile().id, scopedOwnerId(kHome, QStringLiteral("owner-1")));

    bool sawPassword = false;
    for (const auto& request : fixture.transport.requests) {
        if (request.url.path() != QStringLiteral("/v1/auth/password")) {
            continue;
        }
        sawPassword = true;
        QCOMPARE(request.url.toString(), kHome + QStringLiteral("/v1/auth/password"));
        const QJsonObject body = QJsonDocument::fromJson(request.body).object();
        QCOMPARE(body.value(QStringLiteral("name")).toString(), QStringLiteral("Dev"));
        QCOMPARE(body.value(QStringLiteral("password")).toString(), QStringLiteral("secret pw"));
        QVERIFY(request.header("Authorization").isEmpty());
    }
    QVERIFY(sawPassword);
}

void AccountServerTest::browserSignInOpensATypedAddress()
{
    AccountSessionFixture fixture;
    fixture.client.setServer(homeServer());
    const QFuture<Result<void>> outcome = fixture.service.beginSignIn();
    QCOMPARE(fixture.links.openedTyped.size(), 1);
    QVERIFY(fixture.links.openedTyped.last().toString().startsWith(kHome + QStringLiteral("/v1/sso/authorize?")));
    fixture.service.cancelSignIn();
    const std::optional<Result<void>> result = waitFor(outcome);
    QVERIFY(result.has_value());
    QCOMPARE(result->failure().kind, FailureKind::Cancelled);
}

void AccountServerTest::readsAnOAuthSignIn()
{
    const QByteArray description = "{\"name\":\"Box\",\"signIn\":{\"browser\":{\"authorizePath\":\"/oidc/auth\","
                                   "\"tokenPath\":\"/oidc/token\",\"clientId\":\"last-music-player\","
                                   "\"sessionPath\":\"/v1/sign-in/key\"}}}";
    const std::optional<AccountServer> server = parseAccountServer(description, kHome);
    QVERIFY(server.has_value());
    QVERIFY(server->browserSignIn);
    QVERIFY(server->oauth.has_value());
    QCOMPARE(server->oauth->tokenPath, QStringLiteral("/oidc/token"));
    QCOMPARE(server->oauth->sessionPath, QStringLiteral("/v1/sign-in/key"));
    QCOMPARE(deserializeAccountServer(serializeAccountServer(*server)), server);

    const auto parses = [](const char* authorize, const char* client, const char* session) {
        QJsonObject browser{{QStringLiteral("authorizePath"), QString::fromUtf8(authorize)},
                            {QStringLiteral("tokenPath"), QStringLiteral("/t")}};
        if (client != nullptr) {
            browser.insert(QStringLiteral("clientId"), QString::fromUtf8(client));
        }
        if (session != nullptr) {
            browser.insert(QStringLiteral("sessionPath"), QString::fromUtf8(session));
        }
        const QJsonObject root{{QStringLiteral("name"), QStringLiteral("Box")},
                               {QStringLiteral("signIn"), QJsonObject{{QStringLiteral("browser"), browser}}}};
        return parseAccountServer(QJsonDocument(root).toJson(QJsonDocument::Compact), kHome).has_value();
    };
    QVERIFY(parses("/a", "c", nullptr));
    QVERIFY(parses("/a", "c", "/s"));
    QVERIFY(!parses("https://evil.example/a", "c", nullptr));
    QVERIFY(!parses("//evil.example/a", "c", nullptr));
    QVERIFY(!parses("/a/../b", "c", nullptr));
    QVERIFY(!parses("/a?x=1", "c", nullptr));
    QVERIFY(!parses("/a", "c d", nullptr));
    QVERIFY(!parses("/a", nullptr, nullptr));
    QVERIFY(!parses("/a", "c", "s"));
}

void AccountServerTest::signsInWithOAuthAndTradesForASession()
{
    AccountSessionFixture fixture;
    AccountServer server = homeServer();
    server.oauth = lmp::core::account::OAuthBrowserSignIn{.authorizePath = QStringLiteral("/oidc/auth"),
                                                          .tokenPath = QStringLiteral("/oidc/token"),
                                                          .clientId = QStringLiteral("last-music-player"),
                                                          .sessionPath = QStringLiteral("/v1/sign-in/key")};
    fixture.client.setServer(server);
    fixture.transport.script(QStringLiteral("/oidc/token"),
                             AccountSessionFixture::tokenAnswer(QStringLiteral("short-token")));
    fixture.transport.script(QStringLiteral("/v1/sign-in/key"),
                             AccountSessionFixture::tokenAnswer(QStringLiteral("lms_session")));
    fixture.transport.script(lmp::test::kProfilePath, AccountSessionFixture::profileAnswer(QStringLiteral("owner-1")));

    const QFuture<Result<void>> outcome = fixture.service.beginSignIn();
    QCOMPARE(fixture.links.openedTyped.size(), 1);
    const QUrl opened = fixture.links.openedTyped.last();
    QCOMPARE(opened.toString(QUrl::RemoveQuery), kHome + QStringLiteral("/oidc/auth"));
    const QUrlQuery authorize(opened);
    QCOMPARE(authorize.queryItemValue(QStringLiteral("client_id")), QStringLiteral("last-music-player"));
    QCOMPARE(authorize.queryItemValue(QStringLiteral("response_type")), QStringLiteral("code"));
    QCOMPARE(authorize.queryItemValue(QStringLiteral("scope")), QStringLiteral("openid"));
    QCOMPARE(authorize.queryItemValue(QStringLiteral("code_challenge_method")), QStringLiteral("S256"));
    const QString redirect = authorize.queryItemValue(QStringLiteral("redirect_uri"), QUrl::FullyDecoded);

    QVERIFY(fixture.returnFromBrowser("code-1"));
    const std::optional<Result<void>> result = waitFor(outcome);
    QVERIFY(result.has_value());
    QVERIFY(result->isOk());
    QCOMPARE(fixture.service.profile().id, scopedOwnerId(kHome, QStringLiteral("owner-1")));

    bool sawToken = false;
    bool sawSession = false;
    for (const auto& request : fixture.transport.requests) {
        if (request.url.path() == QStringLiteral("/oidc/token")) {
            sawToken = true;
            QCOMPARE(request.header("Content-Type"), QByteArray("application/x-www-form-urlencoded"));
            QVERIFY(request.header("Authorization").isEmpty());
            const QUrlQuery form(QString::fromLatin1(request.body));
            QCOMPARE(form.queryItemValue(QStringLiteral("code")), QStringLiteral("code-1"));
            QCOMPARE(form.queryItemValue(QStringLiteral("redirect_uri"), QUrl::FullyDecoded), redirect);
            QCOMPARE(form.queryItemValue(QStringLiteral("code_verifier")).size(), 43);
        }
        if (request.url.path() == QStringLiteral("/v1/sign-in/key")) {
            sawSession = true;
            QCOMPARE(request.header("Authorization"), QByteArray("Bearer short-token"));
        }
        if (request.url.path() == lmp::test::kProfilePath) {
            QCOMPARE(request.header("Authorization"), QByteArray("Bearer lms_session"));
        }
    }
    QVERIFY(sawToken && sawSession);
}

QTEST_GUILESS_MAIN(AccountServerTest)
#include "tst_account_server.moc"
