#include "core/broadcast/PiecePlaylist.h"

#include <QHash>

#include <algorithm>
#include <cmath>

namespace lmp::core::broadcast {

namespace {

constexpr QByteArrayView kFirstLine{"#EXTM3U"};
constexpr QByteArrayView kByteOrderMark{"\xEF\xBB\xBF"};

// For a playlist that doesn't say how long its pieces are.
constexpr double UsualPieceSeconds = 6.0;
constexpr double LongestPieceSeconds = 60.0;

constexpr double SecondsBehind = 15.0;
constexpr qsizetype FewestPiecesBehind = 2;

struct Version {
    QUrl address;
    int bandwidth = 0;
    bool hasPictures = false;
};

struct Line {
    QByteArray name;
    QByteArray value;

    [[nodiscard]] bool isTag() const { return name.startsWith('#'); }
};

// A tag with what follows its colon; an address whole, as the name.
[[nodiscard]] QList<Line> linesOf(const QByteArray& content)
{
    QList<Line> lines;
    for (const QByteArray& raw : content.split('\n')) {
        const QByteArray text = raw.trimmed();
        if (text.isEmpty()) {
            continue;
        }
        const qsizetype colon = text.startsWith('#') ? text.indexOf(':') : -1;
        lines.append(colon < 0 ? Line{text, {}} : Line{text.first(colon), text.sliced(colon + 1)});
    }
    return lines;
}

// Reads NAME=value,NAME="value, with commas".
[[nodiscard]] QHash<QByteArray, QByteArray> attributesIn(const QByteArray& list)
{
    QHash<QByteArray, QByteArray> attributes;
    qsizetype position = 0;
    while (position < list.size()) {
        const qsizetype equals = list.indexOf('=', position);
        if (equals < 0) {
            break;
        }
        const QByteArray name = list.sliced(position, equals - position).trimmed();
        const bool isQuoted = equals + 1 < list.size() && list.at(equals + 1) == '"';
        const qsizetype start = equals + (isQuoted ? 2 : 1);
        const qsizetype found = list.indexOf(isQuoted ? '"' : ',', start);
        const qsizetype end = found < 0 ? list.size() : found;
        attributes.insert(name, list.sliced(start, end - start));

        const qsizetype comma = list.indexOf(',', end);
        position = comma < 0 ? list.size() : comma + 1;
    }
    return attributes;
}

[[nodiscard]] double secondsIn(const QByteArray& text, double otherwise)
{
    bool isNumber = false;
    const double seconds = text.trimmed().toDouble(&isNumber);
    return isNumber && std::isfinite(seconds) && seconds > 0.0 ? std::min(seconds, LongestPieceSeconds) : otherwise;
}

[[nodiscard]] std::optional<QUrl> resolved(const QByteArray& address, const QUrl& base)
{
    const QUrl url = base.resolved(QUrl::fromEncoded(address));
    const bool isWeb = url.scheme() == QLatin1StringView("https") || url.scheme() == QLatin1StringView("http");
    return url.isValid() && isWeb ? std::optional(url) : std::nullopt;
}

[[nodiscard]] QList<Version> versionsIn(const QByteArray& content, const QUrl& base)
{
    QList<Version> versions;
    std::optional<Version> next;
    for (const Line& line : linesOf(content)) {
        if (line.name == "#EXT-X-STREAM-INF") {
            const QHash<QByteArray, QByteArray> attributes = attributesIn(line.value);
            next = Version{{}, attributes.value("BANDWIDTH").toInt(), attributes.contains("RESOLUTION")};
            continue;
        }
        if (!next || line.isTag()) {
            continue;
        }
        if (const std::optional<QUrl> address = resolved(line.name, base)) {
            next->address = *address;
            versions.append(*next);
        }
        next.reset();
    }
    return versions;
}

[[nodiscard]] bool isBetter(const Version& version, const Version& other)
{
    if (version.hasPictures != other.hasPictures) {
        return other.hasPictures;
    }
    return version.hasPictures ? version.bandwidth < other.bandwidth : version.bandwidth > other.bandwidth;
}

[[nodiscard]] bool canBeJoined(const Line& line)
{
    if (line.name == "#EXT-X-KEY") {
        return attributesIn(line.value).value("METHOD") == "NONE";
    }
    return line.name != "#EXT-X-MAP" && line.name != "#EXT-X-BYTERANGE";
}

} // namespace

bool isPiecePlaylist(const QByteArray& contentType, const QUrl& address)
{
    return contentType.toLower().contains("mpegurl")
        || address.path().endsWith(QLatin1StringView(".m3u8"), Qt::CaseInsensitive);
}

std::optional<QUrl> bestVersionIn(const QByteArray& content, const QUrl& base)
{
    const QList<Version> versions = versionsIn(content, base);
    if (versions.isEmpty()) {
        return std::nullopt;
    }
    // min_element: the first of equals.
    return std::ranges::min_element(versions, &isBetter)->address;
}

std::optional<PiecePlaylist> parsePiecePlaylist(const QByteArray& content, const QUrl& base)
{
    const QByteArray text = content.startsWith(kByteOrderMark) ? content.sliced(kByteOrderMark.size()) : content;
    if (!text.startsWith(kFirstLine)) {
        return std::nullopt;
    }

    PiecePlaylist playlist{.pieces = {}, .pieceSeconds = UsualPieceSeconds, .hasEnded = false};
    qint64 number = 0;
    double seconds = UsualPieceSeconds;
    for (const Line& line : linesOf(text)) {
        if (!canBeJoined(line)) {
            return std::nullopt;
        }
        if (line.name == "#EXT-X-TARGETDURATION") {
            playlist.pieceSeconds = secondsIn(line.value, UsualPieceSeconds);
        } else if (line.name == "#EXT-X-MEDIA-SEQUENCE") {
            number = line.value.trimmed().toLongLong();
        } else if (line.name == "#EXTINF") {
            seconds = secondsIn(line.value.split(',').constFirst(), playlist.pieceSeconds);
        } else if (line.name == "#EXT-X-ENDLIST") {
            playlist.hasEnded = true;
        }
        if (line.isTag()) {
            continue;
        }
        if (const std::optional<QUrl> address = resolved(line.name, base)) {
            playlist.pieces.append({*address, number, seconds});
        }
        ++number;
    }
    return playlist;
}

QList<PlaylistPiece> piecesToStartWith(const PiecePlaylist& playlist)
{
    if (playlist.hasEnded) {
        return playlist.pieces;
    }
    qsizetype count = 0;
    double seconds = 0.0;
    while (count < playlist.pieces.size() && (seconds < SecondsBehind || count < FewestPiecesBehind)) {
        ++count;
        seconds += playlist.pieces.at(playlist.pieces.size() - count).seconds;
    }
    return playlist.pieces.last(count);
}

QList<PlaylistPiece> piecesFrom(const PiecePlaylist& playlist, qint64 next)
{
    const QList<PlaylistPiece>& pieces = playlist.pieces;
    if (pieces.isEmpty()) {
        return {};
    }
    if (pieces.constLast().number + pieces.size() < next) {
        return piecesToStartWith(playlist);
    }
    const auto first = std::ranges::find_if(pieces, [next](const PlaylistPiece& piece) { return piece.number >= next; });
    return pieces.sliced(first - pieces.cbegin());
}

} // namespace lmp::core::broadcast
