#include "core/radiometa/StationRanking.h"

#include <QHostAddress>
#include <QLatin1StringView>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <array>
#include <utility>

namespace lmp::core::radiometa {

namespace {

// How much more or less a click counts. By clicks alone, streams that one
// person runs from a rented server crowd out the real broadcasters.
constexpr double OnAirWeight = 4.0;
constexpr double InPiecesWeight = 3.0;
constexpr double PublicRadioWeight = 2.0;
constexpr double OwnPortWeight = 0.25;
constexpr double RentedWeight = 0.125;

constexpr QLatin1StringView kPublicRadio{"public radio"};

// Where anyone can start a stream within minutes.
constexpr std::array kRentedHosts{
    QLatin1StringView("airtime.pro"),      QLatin1StringView("asurahosting.com"),
    QLatin1StringView("caster.fm"),        QLatin1StringView("citrus3.com"),
    QLatin1StringView("exclusive.radio"),  QLatin1StringView("fastcast4u.com"),
    QLatin1StringView("listen2myradio.com"), QLatin1StringView("mystreaming.net"),
    QLatin1StringView("radio.co"),         QLatin1StringView("radioboss.fm"),
    QLatin1StringView("radioca.st"),       QLatin1StringView("radiojar.com"),
    QLatin1StringView("rcast.net"),        QLatin1StringView("shoutca.st"),
    QLatin1StringView("streamerr.co"),     QLatin1StringView("uber.radio"),
    QLatin1StringView("yesstreaming.net"), QLatin1StringView("zeno.fm"),
};

// Names its frequency: 98.3, 101,4 or 1458 AM.
[[nodiscard]] bool isOnAir(const QString& name)
{
    static const QRegularExpression frequency(
        QStringLiteral(R"((^|[^\d.,])((8[7-9]|9\d|10[0-8])[.,]\d{1,2}([^\d]|$)|(5[3-9]\d|[6-9]\d\d|1[0-7]\d\d) ?(am|khz)\b))"),
        QRegularExpression::CaseInsensitiveOption);
    return frequency.match(name).hasMatch();
}

[[nodiscard]] bool isTelevision(const StationEntry& entry)
{
    static const QRegularExpression pictureSize(QStringLiteral(R"(\b(720|1080)p\b)"),
                                                QRegularExpression::CaseInsensitiveOption);
    return pictureSize.match(entry.name).hasMatch();
}

[[nodiscard]] bool isRented(const QString& host)
{
    if (QHostAddress number; number.setAddress(host)) {
        return true;
    }
    return std::ranges::any_of(kRentedHosts, [&host](QLatin1StringView rented) {
        return host == rented || (host.endsWith(rented) && host.at(host.size() - rented.size() - 1) == u'.');
    });
}

[[nodiscard]] bool hasOwnPort(const QUrl& address)
{
    constexpr int HttpPort = 80;
    constexpr int HttpsPort = 443;
    const int port = address.port(HttpsPort);
    return port != HttpPort && port != HttpsPort;
}

[[nodiscard]] double weightOf(const StationEntry& entry)
{
    const QUrl address(entry.address);
    if (!address.isValid()) {
        return 0.0;
    }
    double weight = entry.clicks;
    const bool onAir = isOnAir(entry.name);
    if (onAir) {
        weight *= OnAirWeight;
    } else if (entry.isInPieces) {
        weight *= InPiecesWeight;
    }
    if (entry.tags.contains(kPublicRadio, Qt::CaseInsensitive)) {
        weight *= PublicRadioWeight;
    }

    if (isRented(address.host())) {
        weight *= RentedWeight;
    } else if (!onAir && hasOwnPort(address)) {
        weight *= OwnPortWeight;
    }
    return weight;
}

} // namespace

QList<StationEntry> ranked(QList<StationEntry> entries)
{
    entries.removeIf(&isTelevision);

    QList<std::pair<double, StationEntry>> weighed;
    weighed.reserve(entries.size());
    for (StationEntry& entry : entries) {
        const double weight = weightOf(entry);
        weighed.emplaceBack(weight, std::move(entry));
    }
    std::ranges::stable_sort(weighed, std::ranges::greater{}, &std::pair<double, StationEntry>::first);
    std::ranges::transform(weighed, entries.begin(), [](auto& pair) { return std::move(pair.second); });
    return entries;
}

QString stationKey(const QString& name)
{
    static const QRegularExpression quality(QStringLiteral(R"(\b(\d+ ?k(bps|bit/s)?|hls|mp3|aac\+?)\b)"),
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression symbols(QStringLiteral(R"([^\p{L}\p{M}\p{N}]+)"));
    QString key = name;
    key.remove(quality).remove(symbols);
    return (key.isEmpty() ? name.trimmed() : key).toLower();
}

} // namespace lmp::core::radiometa
