#include "core/remote/MediaAddresses.h"

#include "core/account/AccountUrlPolicy.h"
#include "core/net/ProviderUrlCredential.h"
#include "core/net/RemoteUrlPolicy.h"
#include "core/text/CaseFold.h"

#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLatin1StringView>

namespace lmp::core::remote {

namespace {

[[nodiscard]] QString withoutFragment(const QString& url)
{
    const qsizetype fragment = url.indexOf(QLatin1Char('#'));
    return fragment < 0 ? url : url.left(fragment);
}

[[nodiscard]] QStringView withoutTrailingSlashes(QStringView base)
{
    while (base.endsWith(QLatin1Char('/')) || base.endsWith(QLatin1Char('\\'))) {
        base.chop(1);
    }
    return base;
}

} // namespace

bool isUnderBaseAddress(const QString& url, const QString& baseUrl, QStringView path)
{
    const QStringView base = withoutTrailingSlashes(baseUrl);
    return !base.isEmpty() && foldCaseAscii(withoutFragment(url)).startsWith(foldCaseAscii(base) + foldCaseAscii(path));
}

QString accountStreamUrl(const QString& filePath, const QString& mediaOrigin)
{
    if (!net::isHttpUrl(filePath) || !isUnderBaseAddress(filePath, mediaOrigin, u"/v1/stream/")) {
        return {};
    }
    return withoutFragment(net::removeLegacyProviderUrlCredential(filePath));
}

QString accountArtworkUrl(const QString& artworkUrl, const QString& mediaOrigin)
{
    if (!net::isHttpUrl(artworkUrl) || !foldCaseAscii(artworkUrl).contains(QLatin1StringView("/v1/artwork"))) {
        return artworkUrl;
    }
    if (!isUnderBaseAddress(artworkUrl, mediaOrigin, u"/v1/artwork")) {
        return {};
    }
    return withoutFragment(net::removeLegacyProviderUrlCredential(artworkUrl));
}

QString trustedAccountStreamUrl(const QString& filePath, const QString& mediaOrigin, qint64 nowMsSinceEpoch,
                                account::LoopbackHttp httpRule)
{
    const QString stream = accountStreamUrl(filePath, mediaOrigin);
    if (stream.isEmpty()
        || !account::isTrustedAccountMediaUrl(stream, mediaOrigin, account::AccountMediaScope::Stream,
                                              nowMsSinceEpoch, httpRule)) {
        return {};
    }
    return stream;
}

namespace {

[[nodiscard]] platform::AudioCodec codecNamed(const QString& name)
{
    using platform::AudioCodec;
    static const QHash<QString, AudioCodec> codecs{
        {QStringLiteral("aac"), AudioCodec::Aac},   {QStringLiteral("mp3"), AudioCodec::Mp3},
        {QStringLiteral("flac"), AudioCodec::Flac}, {QStringLiteral("alac"), AudioCodec::Alac},
        {QStringLiteral("pcm"), AudioCodec::Pcm},   {QStringLiteral("opus"), AudioCodec::Opus},
        {QStringLiteral("vorbis"), AudioCodec::Vorbis},
    };
    return codecs.value(name.toLower(), AudioCodec::Unknown);
}

[[nodiscard]] std::optional<platform::AudioFormat> declaredFormat(const QJsonObject& audio)
{
    platform::AudioFormat format;
    format.codec = codecNamed(audio.value(QLatin1StringView("codec")).toString());
    if (format.codec == platform::AudioCodec::Unknown) {
        return std::nullopt;
    }
    // A value outside what audio can be is left unknown.
    const auto number = [&audio](QLatin1StringView key, int highest) {
        const int value = audio.value(key).toInt();
        return value > 0 && value <= highest ? value : 0;
    };
    format.bitsPerSample = number(QLatin1StringView("bitDepth"), 64);
    format.sampleRateHz = number(QLatin1StringView("sampleRate"), 12'000'000);
    format.bitrate = number(QLatin1StringView("bitrate"), 200'000'000);
    return format;
}

} // namespace

ResolvedStream parseResolvedStream(const QByteArray& body)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return {};
    }
    const QJsonValue result = document.object().value(QLatin1StringView("result"));
    if (!result.isObject()) {
        return {};
    }
    const QJsonObject object = result.toObject();
    const auto text = [&object](QLatin1StringView key) {
        const QJsonValue value = object.value(key);
        return value.isString() ? value.toString() : QString();
    };
    return {text(QLatin1StringView("streamUrl")), text(QLatin1StringView("artworkUrl")),
            declaredFormat(object.value(QLatin1StringView("audio")).toObject())};
}

} // namespace lmp::core::remote
