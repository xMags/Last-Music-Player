#include "core/melometa/Songwriters.h"

#include "core/library/SameSong.h"
#include "core/model/DisplayTitle.h"
#include "core/net/HttpMessage.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>

namespace lmp::core::melometa {

namespace {

[[nodiscard]] QFuture<Songwriters::Outcome> ready(const Songwriters::Outcome& outcome)
{
    return QtFuture::makeReadyValueFuture(outcome);
}

// The recordings of the wanted song, best match first.
[[nodiscard]] QStringList recordingsOf(const QByteArray& answer, const SongKey& wanted)
{
    QStringList ids;
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    for (const QJsonValue& entry : root.value(QLatin1StringView("recordings")).toArray()) {
        const QJsonObject recording = entry.toObject();
        QStringList artists;
        for (const QJsonValue& credit : recording.value(QLatin1StringView("artist-credit")).toArray()) {
            artists.append(credit.toObject().value(QLatin1StringView("name")).toString());
        }
        const QString title = recording.value(QLatin1StringView("title")).toString();
        if (sameSongKeys(wanted, songKey(displayTitle(title), artists.join(QStringLiteral(", "))))) {
            ids.append(recording.value(QLatin1StringView("id")).toString());
        }
    }
    return ids.mid(0, Songwriters::MaxRecordings);
}

[[nodiscard]] bool isWriting(const QString& role)
{
    return role == QLatin1StringView("writer") || role == QLatin1StringView("composer")
        || role == QLatin1StringView("lyricist");
}

[[nodiscard]] QStringList writersOf(const QByteArray& answer)
{
    QStringList writers;
    const QJsonObject recording = QJsonDocument::fromJson(answer).object();
    for (const QJsonValue& link : recording.value(QLatin1StringView("relations")).toArray()) {
        const QJsonObject work = link.toObject().value(QLatin1StringView("work")).toObject();
        for (const QJsonValue& credit : work.value(QLatin1StringView("relations")).toArray()) {
            const QJsonObject person = credit.toObject();
            const QString name =
                person.value(QLatin1StringView("artist")).toObject().value(QLatin1StringView("name")).toString();
            // "[traditional]" and "[unknown]" are nobody.
            const bool isAPerson = !name.isEmpty() && !name.startsWith(QLatin1Char('['));
            if (isAPerson && isWriting(person.value(QLatin1StringView("type")).toString())
                && !writers.contains(name)) {
                writers.append(name);
            }
        }
    }
    return writers;
}

} // namespace

Songwriters::Songwriters(MelometaClient& client, QObject* parent)
    : QObject(parent)
    , m_client(client)
{
}

QFuture<Songwriters::Outcome> Songwriters::find(const QString& title, const QString& artist)
{
    const QString shownTitle = displayTitle(title);
    if (shownTitle.isEmpty() || artist.isEmpty()) {
        return ready(QStringList());
    }
    return m_client.findRecordings(shownTitle, firstCreditedArtist(artist))
        .then(this,
              [this, wanted = songKey(shownTitle, artist)](const Result<net::HttpResponse>& answer) {
                  return answer ? firstWriters(recordingsOf(answer.value().body, wanted)) : ready(answer.failure());
              })
        .unwrap();
}

QFuture<Songwriters::Outcome> Songwriters::firstWriters(QStringList recordingIds)
{
    if (recordingIds.isEmpty()) {
        return ready(QStringList());
    }
    const QString id = recordingIds.takeFirst();
    return m_client.recordingWorks(id)
        .then(this,
              [this, recordingIds](const Result<net::HttpResponse>& answer) {
                  if (!answer) {
                      return ready(answer.failure());
                  }
                  const QStringList writers = writersOf(answer.value().body);
                  return writers.isEmpty() ? firstWriters(recordingIds) : ready(writers);
              })
        .unwrap();
}

} // namespace lmp::core::melometa
