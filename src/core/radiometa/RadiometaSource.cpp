#include "core/radiometa/RadiometaSource.h"

#include "core/net/Json.h"
#include "core/radiometa/StationList.h"

#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>
#include <QtConcurrentRun>

#include <chrono>

namespace lmp::core::radiometa {

namespace {

constexpr qsizetype MaxNamed = 60;
// Enough of a country to sort by language or music.
constexpr qsizetype MaxInCountry = 400;
// The directory's own order is by clicks alone; see ranked().
constexpr int MaxAsked = 1000;
constexpr qsizetype LongestName = 100;

constexpr std::chrono::seconds ListTimeout{12};
constexpr std::chrono::seconds AddressTimeout{6};
constexpr qint64 MostListBytes = 8 * 1024 * 1024;
constexpr qint64 MostAddressBytes = 64 * 1024;

// What is popular changes slowly.
constexpr net::StoredAnswers::Limits kListLimits{.fresh = std::chrono::hours(24), .budgetBytes = 48LL * 1024 * 1024};
// Always asked for anew; a kept one only helps while the directory is away.
constexpr net::StoredAnswers::Limits kAddressLimits{.fresh = std::chrono::hours(0), .budgetBytes = 1024LL * 1024};

[[nodiscard]] QUrl directoryUrl(const QString& path)
{
    return QUrl(QLatin1StringView("https://") + DirectoryServers::DirectoryHost + path);
}

[[nodiscard]] QUrl searchUrl(const QString& name, const QString& country)
{
    QUrlQuery wishes{{QStringLiteral("order"), QStringLiteral("clickcount")},
                     {QStringLiteral("reverse"), QStringLiteral("true")},
                     {QStringLiteral("hidebroken"), QStringLiteral("true")},
                     {QStringLiteral("limit"), QString::number(MaxAsked)}};
    if (!name.isEmpty()) {
        wishes.addQueryItem(QStringLiteral("name"), QString::fromLatin1(QUrl::toPercentEncoding(name)));
    } else if (!country.isEmpty()) {
        wishes.addQueryItem(QStringLiteral("countrycode"), country.toUpper());
    }
    QUrl url = directoryUrl(QStringLiteral("/json/stations/search"));
    url.setQuery(wishes);
    return url;
}

[[nodiscard]] Result<TrackSource> sourceIn(const Result<net::HttpResponse>& answer)
{
    if (!answer) {
        return answer.failure();
    }
    const Result<QJsonObject> station = json::parseObject(answer.value().body);
    if (!station) {
        return station.failure();
    }
    const QUrl address(station.value().value(QLatin1StringView("url")).toString());
    if (!address.isValid() || address.isEmpty()) {
        return Failure::of(FailureKind::NotFound, QStringLiteral("the directory knows no address"));
    }
    TrackSource source(address);
    source.reach = platform::BroadcastReach::InternetOnly;
    return source;
}

} // namespace

RadiometaSource::RadiometaSource(const Dependencies& dependencies, QObject* parent)
    : QObject(parent)
    , m_directory(dependencies.transport, dependencies.userAgent)
    , m_storedLists(m_directory, dependencies.answersFolder + QStringLiteral("/lists"), kListLimits)
    , m_storedAddresses(m_directory, dependencies.answersFolder + QStringLiteral("/addresses"), kAddressLimits)
{
}

QFuture<RadiometaSource::Stations> RadiometaSource::stations(const QString& name, const QString& country)
{
    const QString wanted = name.simplified().toLower().left(LongestName);
    net::HttpRequest request;
    request.url = searchUrl(wanted, country);
    request.timeout = ListTimeout;
    request.maxResponseBytes = MostListBytes;

    const qsizetype limit = wanted.isEmpty() ? MaxInCountry : MaxNamed;
    return m_storedLists.send(request)
        .then(this,
              [limit](const Result<net::HttpResponse>& answer) {
                  // A megabyte takes too long to read between two frames.
                  return answer ? QtConcurrent::run(&stationsIn, answer.value().body, limit)
                                : QtFuture::makeReadyValueFuture(Stations(answer.failure()));
              })
        .unwrap();
}

QFuture<Result<TrackSource>> RadiometaSource::resolve(const Track& station)
{
    const std::optional<QString> id = directoryStationId(station);
    if (!id) {
        return QtFuture::makeReadyValueFuture(
            Result<TrackSource>(Failure::of(FailureKind::NotFound, QStringLiteral("not a station of the directory"))));
    }
    net::HttpRequest request;
    request.url = directoryUrl(QStringLiteral("/json/url/") + *id);
    request.timeout = AddressTimeout;
    request.maxResponseBytes = MostAddressBytes;
    return m_storedAddresses.send(request).then(this, &sourceIn);
}

} // namespace lmp::core::radiometa
