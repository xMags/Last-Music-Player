#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrlQuery>

#include <deque>

#include "FakeHttpTransport.h"

namespace lmp::test {

// The account service as far as the library needs it: likes, plays, playlists
// and preferences. It reads what FakeHttpTransport was asked and answers in
// two steps, so that a change can have been made while its answer is still on
// the way, or never arrives.
class FakeMusicService {
public:
    enum class Fault { None, Busy, Refused, AnswerLost };

    explicit FakeMusicService(FakeHttpTransport& transport)
        : m_transport(transport)
        , m_read(transport.requests.size())
    {
    }

    // Carries out the oldest request not seen yet. False when there is none.
    bool work(Fault fault = Fault::None)
    {
        if (m_read >= m_transport.requests.size()) {
            return false;
        }
        const core::net::HttpRequest request = m_transport.requests.at(m_read++);
        const QString path = request.url.path();
        if (fault == Fault::Busy) {
            m_answers.push_back({path, FakeHttpTransport::failed(core::FailureKind::Server, 503)});
            return true;
        }
        if (fault == Fault::Refused) {
            m_answers.push_back({path, FakeHttpTransport::failed(core::FailureKind::Unknown, 400)});
            return true;
        }
        const QJsonObject answer = carryOut(request);
        if (fault == Fault::AnswerLost) {
            m_answers.push_back({path, FakeHttpTransport::failed(core::FailureKind::Network)});
            return true;
        }
        m_answers.push_back({path, FakeHttpTransport::ok(QJsonDocument(answer).toJson(QJsonDocument::Compact))});
        return true;
    }

    // Delivers the oldest answer. False when there is none.
    bool deliver()
    {
        if (m_answers.empty()) {
            return false;
        }
        const Answer answer = std::move(m_answers.front());
        m_answers.pop_front();
        (void)m_transport.answer(answer.path, answer.outcome);
        return true;
    }

    struct Playlist {
        QString name;
        QStringList songs;
        friend bool operator==(const Playlist&, const Playlist&) = default;
    };

    QSet<QString> liked;
    QMap<QString, Playlist> playlists;
    QStringList playedEvents;

private:
    struct Answer {
        QString path;
        FakeHttpTransport::Outcome outcome;
    };

    QJsonObject carryOut(const core::net::HttpRequest& request)
    {
        const QJsonObject body = QJsonDocument::fromJson(request.body).object();
        const QString path = request.url.path();
        if (path == QLatin1StringView("/v1/music/library")) {
            return library();
        }
        if (path == QLatin1StringView("/v1/music/liked")) {
            changeLike(request, body);
            return {};
        }
        if (path == QLatin1StringView("/v1/music/history/batch")) {
            return keepPlays(body);
        }
        if (path == QLatin1StringView("/v1/music/preferences")) {
            for (auto value = body.begin(); value != body.end(); ++value) {
                m_preferences.insert(value.key(), value.value());
            }
            return {{QStringLiteral("preferences"), m_preferences}};
        }
        if (path == QLatin1StringView("/v1/music/playlists")) {
            return create(body);
        }
        changePlaylist(request, body, path.section(u'/', 4));
        return {};
    }

    void changeLike(const core::net::HttpRequest& request, const QJsonObject& body)
    {
        if (request.method == core::net::HttpMethod::Delete) {
            liked.remove(QUrlQuery(request.url).queryItemValue(QStringLiteral("id"), QUrl::FullyDecoded));
            return;
        }
        liked.insert(keepSong(body.value(QLatin1StringView("track")).toObject()));
    }

    QJsonObject keepPlays(const QJsonObject& body)
    {
        QJsonArray accepted;
        for (const QJsonValue& value : body.value(QLatin1StringView("events")).toArray()) {
            const QJsonObject event = value.toObject();
            const QString id = event.value(QLatin1StringView("eventId")).toString();
            keepSong(event.value(QLatin1StringView("track")).toObject());
            if (!playedEvents.contains(id)) {
                playedEvents.append(id);
            }
            accepted.append(id);
        }
        return {{QStringLiteral("accepted"), accepted}};
    }

    QJsonObject create(const QJsonObject& body)
    {
        const QString id = QStringLiteral("p%1").arg(++m_created);
        playlists.insert(id, {body.value(QLatin1StringView("name")).toString(), songsIn(body)});
        return {{QStringLiteral("playlist"),
                 QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), playlists.value(id).name}}}};
    }

    // `target` is "<playlist>" or "<playlist>/tracks" or "<playlist>/tracks/<song>".
    void changePlaylist(const core::net::HttpRequest& request, const QJsonObject& body, const QString& target)
    {
        const QString id = target.section(u'/', 0, 0);
        const QString song = target.section(u'/', 2, 2);
        const auto playlist = playlists.find(id);
        if (playlist == playlists.end()) {
            return;
        }
        if (request.method == core::net::HttpMethod::Patch) {
            if (body.contains(QLatin1StringView("name"))) {
                playlist->name = body.value(QLatin1StringView("name")).toString();
            }
            if (body.contains(QLatin1StringView("tracks"))) {
                playlist->songs = songsIn(body);
            }
            return;
        }
        if (request.method == core::net::HttpMethod::Post) {
            const QString added = keepSong(body.value(QLatin1StringView("track")).toObject());
            if (!playlist->songs.contains(added)) {
                playlist->songs.append(added);
            }
            return;
        }
        if (song.isEmpty()) {
            playlists.erase(playlist);
            return;
        }
        playlist->songs.removeAll(song);
    }

    QStringList songsIn(const QJsonObject& body)
    {
        QStringList songs;
        for (const QJsonValue& song : body.value(QLatin1StringView("tracks")).toArray()) {
            songs.append(keepSong(song.toObject()));
        }
        return songs;
    }

    QString keepSong(const QJsonObject& song)
    {
        const QString id = song.value(QLatin1StringView("id")).toString();
        m_songs.insert(id, song);
        return id;
    }

    [[nodiscard]] QJsonObject library() const
    {
        QJsonArray likedSongs;
        for (const QString& id : liked) {
            likedSongs.append(m_songs.value(id));
        }
        QJsonArray lists;
        for (auto playlist = playlists.cbegin(); playlist != playlists.cend(); ++playlist) {
            QJsonArray songs;
            for (const QString& id : playlist->songs) {
                songs.append(m_songs.value(id));
            }
            lists.append(QJsonObject{{QStringLiteral("id"), playlist.key()},
                                     {QStringLiteral("name"), playlist->name},
                                     {QStringLiteral("tracks"), songs}});
        }
        return {{QStringLiteral("liked"), likedSongs}, {QStringLiteral("playlists"), lists}};
    }

    FakeHttpTransport& m_transport;
    qsizetype m_read = 0;
    std::deque<Answer> m_answers;
    QHash<QString, QJsonObject> m_songs;
    QJsonObject m_preferences;
    int m_created = 0;
};

} // namespace lmp::test
