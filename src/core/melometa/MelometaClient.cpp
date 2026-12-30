#include "core/melometa/MelometaClient.h"

#include "core/melometa/MelometaIds.h"

#include <QLatin1StringView>
#include <QRegularExpression>
#include <QUrl>

#include <chrono>
#include <initializer_list>
#include <utility>

namespace lmp::core::melometa {

namespace {

constexpr QLatin1StringView kMusicBrainz{"https://musicbrainz.org/ws/2/"};
constexpr QLatin1StringView kListenBrainzLabs{"https://labs.api.listenbrainz.org/"};
constexpr QLatin1StringView kLrclib{"https://lrclib.net/api/"};
constexpr std::chrono::seconds kTimeout{12};
constexpr qint64 kLargestAnswer = 8 * 1024 * 1024;
constexpr qsizetype kLongestQuery = 200;
// The longest song the lyrics service takes a length for.
constexpr qint64 kLongestSongSeconds = 3600;

// ListenBrainz's name for how it works out which artists are alike.
constexpr QLatin1StringView kSimilarityMethod{
    "session_based_days_7500_session_300_contribution_5_threshold_10_limit_100_filter_True_skip_30"};

using Parameter = std::pair<QLatin1StringView, QString>;

[[nodiscard]] QString withQuery(const QString& address, std::initializer_list<Parameter> parameters)
{
    QString text = address;
    QLatin1Char separator('?');
    for (const auto& [name, value] : parameters) {
        text += separator + name + QLatin1Char('=') + QString::fromLatin1(QUrl::toPercentEncoding(value));
        separator = QLatin1Char('&');
    }
    return text;
}

[[nodiscard]] MelometaClient::Answer get(net::IHttpTransport& transport, const QString& address)
{
    net::HttpRequest request;
    request.url = QUrl(address, QUrl::StrictMode);
    request.headers.append({QByteArrayLiteral("Accept"), QByteArrayLiteral("application/json")});
    request.timeout = kTimeout;
    request.redirects = net::RedirectPolicy::Follow;
    request.maxResponseBytes = kLargestAnswer;
    return transport.send(request);
}

[[nodiscard]] qint64 wholeSeconds(qint64 durationMs)
{
    return (durationMs + 500) / 1000;
}

[[nodiscard]] MelometaClient::Answer refused(const char* why)
{
    return QtFuture::makeReadyValueFuture(
        Result<net::HttpResponse>(Failure::of(FailureKind::Unknown, QLatin1StringView(why))));
}

// MusicBrainz reads a search as a formula; these characters are part of it.
[[nodiscard]] QString plainSearch(const QString& query)
{
    static const QRegularExpression formula(QStringLiteral(R"([+\-&|!(){}\[\]^"~*?:\\/])"));
    QString text = query.left(kLongestQuery);
    text.replace(formula, QStringLiteral(" "));
    // Its operators are words in capitals.
    return text.simplified().toLower();
}

// Words MusicBrainz has to find together, in order.
[[nodiscard]] QString phrase(const QString& words)
{
    QString text = words.left(kLongestQuery);
    text.replace(QLatin1Char('\\'), QLatin1Char(' ')).replace(QLatin1Char('"'), QLatin1Char(' '));
    return QLatin1Char('"') + text.simplified() + QLatin1Char('"');
}

} // namespace

bool isWikipediaLanguage(QStringView language)
{
    static const QRegularExpression pattern(QStringLiteral(R"(\A[a-z][a-z\-]{0,10}[a-z]\z)"));
    return pattern.matchView(language).hasMatch();
}

MelometaClient::MelometaClient(const Transports& transports)
    : m_transports(transports)
{
}

MelometaClient::Answer MelometaClient::searchSongs(const QString& query)
{
    return get(m_transports.listenBrainz,
               withQuery(kListenBrainzLabs + QLatin1StringView("recording-search/json"),
                         {{QLatin1StringView("query"), query.left(kLongestQuery)}}));
}

MelometaClient::Answer MelometaClient::searchArtists(const QString& query)
{
    return get(m_transports.musicBrainz, withQuery(kMusicBrainz + QLatin1StringView("artist"),
                                                   {{QLatin1StringView("query"), plainSearch(query)},
                                                    {QLatin1StringView("limit"), QStringLiteral("8")},
                                                    {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::searchAlbums(const QString& query)
{
    return get(m_transports.musicBrainz, withQuery(kMusicBrainz + QLatin1StringView("release-group"),
                                                   {{QLatin1StringView("query"), plainSearch(query)},
                                                    {QLatin1StringView("limit"), QStringLiteral("12")},
                                                    {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::findAlbum(const QString& title, const QString& artist)
{
    const QString query = QStringLiteral("releasegroup:") + phrase(title) + QStringLiteral(" AND artist:") + phrase(artist);
    return get(m_transports.musicBrainz, withQuery(kMusicBrainz + QLatin1StringView("release-group"),
                                                   {{QLatin1StringView("query"), query},
                                                    {QLatin1StringView("limit"), QStringLiteral("12")},
                                                    {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::artist(const QString& artistId)
{
    if (!isMusicBrainzId(artistId)) {
        return refused("not an artist id");
    }
    return get(m_transports.musicBrainz, withQuery(kMusicBrainz + QLatin1StringView("artist/") + artistId,
                                                   {{QLatin1StringView("inc"), QStringLiteral("url-rels genres")},
                                                    {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::artistReleases(const QString& artistId)
{
    if (!isMusicBrainzId(artistId)) {
        return refused("not an artist id");
    }
    return get(m_transports.musicBrainz,
               withQuery(kMusicBrainz + QLatin1StringView("release-group"),
                         {{QLatin1StringView("artist"), artistId},
                          {QLatin1StringView("type"), QStringLiteral("album|ep|single")},
                          {QLatin1StringView("release-group-status"), QStringLiteral("website-default")},
                          {QLatin1StringView("limit"), QStringLiteral("100")},
                          {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::similarArtists(const QString& artistId)
{
    if (!isMusicBrainzId(artistId)) {
        return refused("not an artist id");
    }
    return get(m_transports.listenBrainz,
               withQuery(kListenBrainzLabs + QLatin1StringView("similar-artists/json"),
                         {{QLatin1StringView("artist_mbids"), artistId},
                          {QLatin1StringView("algorithm"), QString(kSimilarityMethod)}}));
}

MelometaClient::Answer MelometaClient::release(const QString& releaseId)
{
    if (!isMusicBrainzId(releaseId)) {
        return refused("not a release id");
    }
    return get(m_transports.musicBrainz,
               withQuery(kMusicBrainz + QLatin1StringView("release/") + releaseId,
                         {{QLatin1StringView("inc"), QStringLiteral("recordings artist-credits release-groups")},
                          {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::releasesOfGroup(const QString& releaseGroupId)
{
    if (!isMusicBrainzId(releaseGroupId)) {
        return refused("not a release group id");
    }
    // A few editions are enough to find a complete one.
    return get(m_transports.musicBrainz,
               withQuery(kMusicBrainz + QLatin1StringView("release"),
                         {{QLatin1StringView("release-group"), releaseGroupId},
                          {QLatin1StringView("inc"), QStringLiteral("recordings artist-credits release-groups")},
                          {QLatin1StringView("limit"), QStringLiteral("10")},
                          {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::findRecordings(const QString& title, const QString& artist)
{
    const QString query = QStringLiteral("recording:") + phrase(title) + QStringLiteral(" AND artist:") + phrase(artist);
    return get(m_transports.musicBrainz, withQuery(kMusicBrainz + QLatin1StringView("recording"),
                                                   {{QLatin1StringView("query"), query},
                                                    {QLatin1StringView("limit"), QStringLiteral("10")},
                                                    {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::recordingWorks(const QString& recordingId)
{
    if (!isMusicBrainzId(recordingId)) {
        return refused("not a recording id");
    }
    return get(m_transports.musicBrainz,
               withQuery(kMusicBrainz + QLatin1StringView("recording/") + recordingId,
                         {{QLatin1StringView("inc"), QStringLiteral("work-rels work-level-rels artist-rels")},
                          {QLatin1StringView("fmt"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::artistSources(const QString& wikidataId, const QStringList& languages)
{
    QStringList sites;
    for (const QString& language : languages) {
        sites.append(language + QLatin1StringView("wiki"));
    }
    return get(m_transports.wikimedia, withQuery(QStringLiteral("https://www.wikidata.org/w/api.php"),
                                                 {{QLatin1StringView("action"), QStringLiteral("wbgetentities")},
                                                  {QLatin1StringView("ids"), wikidataId},
                                                  {QLatin1StringView("props"), QStringLiteral("claims|sitelinks")},
                                                  {QLatin1StringView("sitefilter"), sites.join(QLatin1Char('|'))},
                                                  {QLatin1StringView("format"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::article(const QString& language, const QString& title)
{
    if (!isWikipediaLanguage(language) || title.isEmpty()) {
        return refused("not an article");
    }
    return get(m_transports.wikimedia,
               QLatin1StringView("https://") + language + QLatin1StringView(".wikipedia.org/api/rest_v1/page/summary/")
                   + QString::fromLatin1(QUrl::toPercentEncoding(title)));
}

MelometaClient::Answer MelometaClient::photo(const QString& fileName)
{
    return get(m_transports.wikimedia,
               withQuery(QStringLiteral("https://commons.wikimedia.org/w/api.php"),
                         {{QLatin1StringView("action"), QStringLiteral("query")},
                          {QLatin1StringView("titles"), QLatin1StringView("File:") + fileName},
                          {QLatin1StringView("prop"), QStringLiteral("imageinfo")},
                          {QLatin1StringView("iiprop"), QStringLiteral("url|extmetadata")},
                          {QLatin1StringView("iiurlwidth"), QStringLiteral("500")},
                          {QLatin1StringView("iiextmetadatafilter"), QStringLiteral("Artist|LicenseShortName")},
                          {QLatin1StringView("format"), QStringLiteral("json")}}));
}

MelometaClient::Answer MelometaClient::lyrics(const QString& title, const QString& artist, qint64 durationMs)
{
    QString address = withQuery(kLrclib + QLatin1StringView("get"),
                                {{QLatin1StringView("track_name"), title.left(kLongestQuery)},
                                 {QLatin1StringView("artist_name"), artist.left(kLongestQuery)}});
    const qint64 seconds = wholeSeconds(durationMs);
    if (seconds > 0 && seconds <= kLongestSongSeconds) {
        address += QLatin1StringView("&duration=") + QString::number(seconds);
    }
    return get(m_transports.lrclib, address);
}

MelometaClient::Answer MelometaClient::searchLyrics(const QString& title, const QString& artist)
{
    return get(m_transports.lrclib, withQuery(kLrclib + QLatin1StringView("search"),
                                              {{QLatin1StringView("track_name"), title.left(kLongestQuery)},
                                               {QLatin1StringView("artist_name"), artist.left(kLongestQuery)}}));
}

} // namespace lmp::core::melometa
