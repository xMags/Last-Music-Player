#pragma once

#include "core/account/AccountUrlPolicy.h"
#include "platform/AudioFormat.h"

#include <QByteArray>
#include <QString>
#include <QStringView>
#include <QtGlobal>

#include <optional>

// The account service's stream and artwork address rules, as earlier versions
// applied them. Pure functions, no I/O.
namespace lmp::core::remote {

// Whether `url`, without its fragment, starts with the base address (less its
// trailing slashes) followed by `path`, compared without regard to case.
[[nodiscard]] bool isUnderBaseAddress(const QString& url, const QString& baseUrl, QStringView path);

// A stream address under "<media origin>/v1/stream/", without its fragment
// and without the obsolete access_token field; empty for any other address.
[[nodiscard]] QString accountStreamUrl(const QString& filePath, const QString& mediaOrigin);

// An artwork address: anything that is not http(s), or has no "/v1/artwork"
// in it, is returned as is; a relay address under "<media origin>
// /v1/artwork" without its fragment and obsolete credential; empty for a
// relay address on another server.
[[nodiscard]] QString accountArtworkUrl(const QString& artworkUrl, const QString& mediaOrigin);

// The song's saved address when it is a stream address of the media origin
// that may be played as it is (account::isTrustedAccountMediaUrl, for the
// stream scope, at `nowMsSinceEpoch`); empty otherwise, and then the song
// must be resolved again.
[[nodiscard]] QString trustedAccountStreamUrl(const QString& filePath, const QString& mediaOrigin,
                                              qint64 nowMsSinceEpoch,
                                              account::LoopbackHttp httpRule = account::loopbackHttpForThisBuild());

// What a resolve answer gives: {"result": {"streamUrl", "artworkUrl",
// "audio": {"codec", "bitDepth", "sampleRate", "bitrate"}}}. All empty when
// the body is not that shape; fields of the wrong type are empty. `format`
// is what the service says the stream holds, and nothing unless it names a
// codec the app knows.
struct ResolvedStream {
    QString streamUrl;
    QString artworkUrl;
    std::optional<platform::AudioFormat> format;
};
[[nodiscard]] ResolvedStream parseResolvedStream(const QByteArray& body);

} // namespace lmp::core::remote
