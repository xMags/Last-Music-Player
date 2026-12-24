#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

namespace lmp::test {

inline QString musicBrainzTestId(int number)
{
    return QStringLiteral("10000000-0000-0000-0000-%1").arg(number, 12, 10, QLatin1Char('0'));
}

inline QJsonObject dailySong(int number)
{
    return {{QStringLiteral("id"), musicBrainzTestId(number)},
            {QStringLiteral("title"), QStringLiteral("Song %1").arg(number)},
            {QStringLiteral("artistId"), musicBrainzTestId(900)},
            {QStringLiteral("artist"), QStringLiteral("Mira Sol")}};
}

// India's lists: one artist and one song.
inline QByteArray countryListsJson()
{
    const QJsonObject artist{{QStringLiteral("id"), musicBrainzTestId(901)},
                             {QStringLiteral("name"), QStringLiteral("Asha Rao")}};
    return QJsonDocument(QJsonObject{{QStringLiteral("format"), 1},
                                     {QStringLiteral("artists"), QJsonArray{artist}},
                                     {QStringLiteral("topSongs"), QJsonArray{dailySong(40)}}})
        .toJson();
}

// One new release, one artist, six top songs, one album, one genre of two
// songs and one decade; India and Brazil have lists of their own.
inline QByteArray dailyListsJson()
{
    QJsonArray topSongs;
    for (int number = 1; number <= 6; ++number) {
        topSongs.append(dailySong(number));
    }
    const QJsonObject release{{QStringLiteral("id"), musicBrainzTestId(800)},
                              {QStringLiteral("title"), QStringLiteral("Night Album")},
                              {QStringLiteral("artist"), QStringLiteral("Mira Sol")},
                              {QStringLiteral("date"), QStringLiteral("2026-12-01")},
                              {QStringLiteral("kind"), QStringLiteral("ep")}};
    const QJsonObject artist{{QStringLiteral("id"), musicBrainzTestId(900)},
                             {QStringLiteral("name"), QStringLiteral("Mira Sol")}};
    const QJsonObject genre{{QStringLiteral("id"), QStringLiteral("hip-hop")},
                            {QStringLiteral("name"), QStringLiteral("Hip-hop")},
                            {QStringLiteral("songs"), QJsonArray{dailySong(20), dailySong(21)}}};
    const QJsonObject album{{QStringLiteral("id"), musicBrainzTestId(810)},
                            {QStringLiteral("title"), QStringLiteral("Old Album")},
                            {QStringLiteral("artist"), QStringLiteral("Mira Sol")}};
    const QJsonObject decade{{QStringLiteral("id"), QStringLiteral("1980s")},
                             {QStringLiteral("name"), QStringLiteral("80s")},
                             {QStringLiteral("songs"), QJsonArray{dailySong(30)}}};
    const auto country = [&artist](const QString& code) {
        return QJsonObject{{QStringLiteral("code"), code}, {QStringLiteral("artists"), QJsonArray{artist}}};
    };
    return QJsonDocument(QJsonObject{{QStringLiteral("format"), 1},
                                     {QStringLiteral("newReleases"), QJsonArray{release}},
                                     {QStringLiteral("artists"), QJsonArray{artist}},
                                     {QStringLiteral("topSongs"), topSongs},
                                     {QStringLiteral("genres"), QJsonArray{genre}},
                                     {QStringLiteral("albums"), QJsonArray{album}},
                                     {QStringLiteral("decades"), QJsonArray{decade}},
                                     {QStringLiteral("countries"),
                                      QJsonArray{country(QStringLiteral("in")), country(QStringLiteral("br")),
                                                 country(QStringLiteral("../x"))}}})
        .toJson();
}

} // namespace lmp::test
