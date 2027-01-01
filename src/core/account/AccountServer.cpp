#include "core/account/AccountServer.h"

#include "core/net/RemoteUrlPolicy.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QUrl>

#include <algorithm>
#include <array>
#include <utility>

namespace lmp::core::account {

namespace {

constexpr qsizetype kMaxNameCharacters = 80;
constexpr qsizetype kMaxFeatureEntries = 64;
constexpr qsizetype kMaxOwnerIdCharacters = 256;

constexpr std::array kKnownFeatures{
    features::Catalog, features::Search,    features::Lyrics,       features::Related,  features::Import,
    features::Shares,  features::Connect,   features::Artists,      features::Countries, features::SearchGroups,
    features::Podcasts, features::Stations, features::Skips,        features::DirectFiles,
    features::LastingHistory,
};

struct KindName {
    AccountServerKind kind;
    QLatin1StringView name;
};

// As the settings file names them; a compatible server has no name there.
constexpr std::array kKindNames{
    KindName{AccountServerKind::Jellyfin, QLatin1StringView("jellyfin")},
    KindName{AccountServerKind::Subsonic, QLatin1StringView("subsonic")},
    KindName{AccountServerKind::Emby, QLatin1StringView("emby")},
};

constexpr QLatin1StringView kKindKey{"kind"};
constexpr QLatin1StringView kPathKey{"path"};

[[nodiscard]] bool hasControlCharacter(const QString& text)
{
    return std::any_of(text.cbegin(), text.cend(), [](QChar character) {
        const char16_t unit = character.unicode();
        return unit < 0x20 || (unit >= 0x7f && unit <= 0x9f);
    });
}

[[nodiscard]] std::optional<QJsonObject> parseObject(const QByteArray& payload)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return std::nullopt;
    }
    return document.object();
}

// "/" then letters, digits and "/._-", at most 256 characters; never "//".
[[nodiscard]] bool isServerPath(const QString& path)
{
    if (!path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1StringView("//")) || path.size() > 256
        || path.contains(QLatin1StringView(".."))) {
        return false;
    }
    return std::all_of(path.cbegin(), path.cend(), [](QChar character) {
        const char16_t unit = character.unicode();
        return (unit >= u'a' && unit <= u'z') || (unit >= u'A' && unit <= u'Z') || (unit >= u'0' && unit <= u'9')
            || unit == u'/' || unit == u'.' || unit == u'_' || unit == u'-';
    });
}

[[nodiscard]] bool isClientId(const QString& id)
{
    return !id.isEmpty() && id.size() <= 128 && std::all_of(id.cbegin(), id.cend(), [](QChar character) {
        const char16_t unit = character.unicode();
        return (unit >= u'a' && unit <= u'z') || (unit >= u'A' && unit <= u'Z') || (unit >= u'0' && unit <= u'9')
            || unit == u'.' || unit == u'_' || unit == u'-';
    });
}

// Nothing when the object is not a valid OAuth sign-in description.
[[nodiscard]] std::optional<OAuthBrowserSignIn> readOAuth(const QJsonObject& object)
{
    OAuthBrowserSignIn oauth;
    const auto text = [&object](QLatin1StringView key) {
        const QJsonValue value = object.value(key);
        return value.isString() ? value.toString() : QString();
    };
    oauth.authorizePath = text(QLatin1StringView("authorizePath"));
    oauth.tokenPath = text(QLatin1StringView("tokenPath"));
    oauth.clientId = text(QLatin1StringView("clientId"));
    oauth.sessionPath = text(QLatin1StringView("sessionPath"));
    if (!isServerPath(oauth.authorizePath) || !isServerPath(oauth.tokenPath) || !isClientId(oauth.clientId)) {
        return std::nullopt;
    }
    if (object.contains(QLatin1StringView("sessionPath")) && !isServerPath(oauth.sessionPath)) {
        return std::nullopt;
    }
    return oauth;
}

[[nodiscard]] std::optional<AccountServer> readServer(const QJsonObject& object, const QString& origin)
{
    const QString trusted = normalizeTrustedAccountOrigin(origin, AccountServerHttp);
    if (trusted.isEmpty()) {
        return std::nullopt;
    }
    const QJsonValue nameValue = object.value(QLatin1StringView("name"));
    const QString name = nameValue.isString() ? nameValue.toString().trimmed() : QString();
    if (name.isEmpty() || name.size() > kMaxNameCharacters || hasControlCharacter(name)) {
        return std::nullopt;
    }

    AccountServer server;
    server.origin = trusted;
    server.name = name;
    const QJsonValue signIn = object.value(QLatin1StringView("signIn"));
    if (signIn.isObject()) {
        const QJsonObject methods = signIn.toObject();
        const QJsonValue browser = methods.value(QLatin1StringView("browser"));
        if (browser.isObject()) {
            server.oauth = readOAuth(browser.toObject());
            if (!server.oauth) {
                return std::nullopt;
            }
            server.browserSignIn = true;
        } else {
            server.browserSignIn = browser.toBool(false);
        }
        server.passwordSignIn = methods.value(QLatin1StringView("password")).toBool(false);
    }
    if (!server.browserSignIn && !server.passwordSignIn) {
        return std::nullopt;
    }

    const QJsonValue listed = object.value(QLatin1StringView("features"));
    if (!listed.isUndefined() && !listed.isNull()) {
        if (!listed.isArray() || listed.toArray().size() > kMaxFeatureEntries) {
            return std::nullopt;
        }
        for (const QJsonValue entry : listed.toArray()) {
            if (!entry.isString()) {
                return std::nullopt;
            }
            const QString feature = entry.toString();
            const bool known = std::find(kKnownFeatures.cbegin(), kKnownFeatures.cend(), feature) != kKnownFeatures.cend();
            if (known && !server.features.contains(feature)) {
                server.features.append(feature);
            }
        }
    }
    return server;
}

// Reads the kind and path of a stored server into `server`; false when either
// is not one this version knows.
[[nodiscard]] bool readKind(const QJsonObject& stored, AccountServer& server)
{
    if (!stored.contains(kKindKey)) {
        return true;
    }
    const QString name = stored.value(kKindKey).toString();
    const auto known = std::find_if(kKindNames.cbegin(), kKindNames.cend(),
                                    [&name](const KindName& entry) { return entry.name == name; });
    const QString path = stored.value(kPathKey).toString();
    if (known == kKindNames.cend() || (!path.isEmpty() && !isServerPath(path))) {
        return false;
    }
    server.kind = known->kind;
    server.path = path;
    return true;
}

} // namespace

std::optional<AccountServerAddress> accountServerAddressFromTyped(const QString& typed)
{
    QString text = typed.trimmed();
    if (text.isEmpty() || hasControlCharacter(text)) {
        return std::nullopt;
    }
    if (!text.contains(QLatin1StringView("://"))) {
        // The host is what comes before a port or path.
        const QUrl probe(QStringLiteral("http://") + text, QUrl::StrictMode);
        const bool local = probe.isValid() && net::isLocalNetworkHost(probe.host());
        text = (local ? QStringLiteral("http://") : QStringLiteral("https://")) + text;
    }
    QUrl url(text, QUrl::StrictMode);
    if (!url.isValid()) {
        return std::nullopt;
    }
    QString path = url.path(QUrl::FullyEncoded);
    while (path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    if (!path.isEmpty() && !isServerPath(path)) {
        return std::nullopt;
    }
    // The rest must be a trusted origin once the path is taken off.
    url.setPath(QString());
    QString origin = normalizeTrustedAccountOrigin(url.toString(QUrl::FullyEncoded), AccountServerHttp);
    if (origin.isEmpty()) {
        return std::nullopt;
    }
    return AccountServerAddress{.origin = std::move(origin), .path = std::move(path)};
}

std::optional<AccountServer> parseAccountServer(const QByteArray& payload, const QString& origin)
{
    const std::optional<QJsonObject> object = parseObject(payload);
    return object ? readServer(*object, origin) : std::nullopt;
}

QString accountServerName(const QString& name, const QString& fallback)
{
    QString kept = name;
    kept.removeIf([](QChar character) { return hasControlCharacter(QString(character)); });
    kept = kept.trimmed().left(kMaxNameCharacters).trimmed();
    return kept.isEmpty() ? fallback : kept;
}

QString serializeAccountServer(const AccountServer& server)
{
    QJsonValue browser(server.browserSignIn);
    if (server.oauth) {
        QJsonObject oauth{
            {QStringLiteral("authorizePath"), server.oauth->authorizePath},
            {QStringLiteral("tokenPath"), server.oauth->tokenPath},
            {QStringLiteral("clientId"), server.oauth->clientId},
        };
        if (!server.oauth->sessionPath.isEmpty()) {
            oauth.insert(QStringLiteral("sessionPath"), server.oauth->sessionPath);
        }
        browser = oauth;
    }
    QJsonObject object{
        {QStringLiteral("origin"), server.origin},
        {QStringLiteral("name"), server.name},
        {QStringLiteral("signIn"),
         QJsonObject{{QStringLiteral("browser"), browser}, {QStringLiteral("password"), server.passwordSignIn}}},
        {QStringLiteral("features"), QJsonArray::fromStringList(server.features)},
    };
    for (const KindName& entry : kKindNames) {
        if (entry.kind == server.kind) {
            object.insert(kKindKey, QString(entry.name));
            object.insert(kPathKey, server.path);
        }
    }
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

std::optional<AccountServer> deserializeAccountServer(const QString& stored)
{
    const std::optional<QJsonObject> object = parseObject(stored.toUtf8());
    if (!object) {
        return std::nullopt;
    }
    const QJsonValue origin = object->value(QLatin1StringView("origin"));
    if (!origin.isString()) {
        return std::nullopt;
    }
    std::optional<AccountServer> server = readServer(*object, origin.toString());
    // Stored as written: the origin must already be in its normal form.
    if (!server || server->origin != origin.toString() || !readKind(*object, *server)) {
        return std::nullopt;
    }
    return server;
}

QString accountServerKey(const QString& address)
{
    const QByteArray digest = QCryptographicHash::hash(address.toLower().toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(digest.toHex().left(16));
}

QString scopedOwnerId(const QString& address, const QString& serverOwnerId)
{
    if (address.isEmpty() || serverOwnerId.isEmpty()) {
        return {};
    }
    QString scoped = QStringLiteral("srv-") + accountServerKey(address) + QLatin1Char(':') + serverOwnerId;
    if (scoped.size() > kMaxOwnerIdCharacters) {
        return {};
    }
    return scoped;
}

} // namespace lmp::core::account
