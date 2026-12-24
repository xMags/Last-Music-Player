#include "core/melometa/MelometaLyrics.h"

#include "core/library/SameSong.h"
#include "core/lyrics/LrcText.h"
#include "core/model/DisplayTitle.h"
#include "core/net/HttpMessage.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QList>
#include <QRegularExpression>
#include <QString>

#include <algorithm>
#include <cmath>
#include <limits>

namespace lmp::core::melometa {

namespace {

using lyrics::LyricsQuery;
using lyrics::LyricsResult;

struct FoundLyrics {
    QString title;
    QString artist;
    LyricsResult lyrics;
};

[[nodiscard]] QFuture<MelometaLyrics::Outcome> ready(const MelometaLyrics::Outcome& outcome)
{
    return QtFuture::makeReadyValueFuture(outcome);
}

[[nodiscard]] bool namesASong(const LyricsQuery& query)
{
    // What the library calls a file without an artist.
    const QLatin1StringView noArtist("unknown artist");
    return !query.title.isEmpty() && !query.artist.isEmpty()
        && query.artist.compare(noArtist, Qt::CaseInsensitive) != 0;
}

[[nodiscard]] FoundLyrics readLyrics(const QJsonObject& entry)
{
    FoundLyrics found;
    found.title = entry.value(QLatin1StringView("trackName")).toString();
    found.artist = entry.value(QLatin1StringView("artistName")).toString();

    LyricsResult& result = found.lyrics;
    result = lyrics::lyricsFromSavedText(entry.value(QLatin1StringView("syncedLyrics")).toString());
    if (const QString plain = entry.value(QLatin1StringView("plainLyrics")).toString(); !plain.trimmed().isEmpty()) {
        result.plain = plain;
    }
    result.found = !result.plain.trimmed().isEmpty();
    result.source = QStringLiteral("lrclib");
    result.instrumental = entry.value(QLatin1StringView("instrumental")).toBool();
    const double seconds = entry.value(QLatin1StringView("duration")).toDouble();
    if (seconds > 0 && seconds < std::numeric_limits<int>::max()) {
        result.durationMs = std::llround(seconds * 1000.0);
    }
    return found;
}

// "Song - Remastered 2011", "Song (2011 Remaster)": the same recording, which
// the service mostly lists under its bare name.
[[nodiscard]] QString withoutRemasterNote(const QString& title)
{
    static const QRegularExpression note(
        QStringLiteral(R"(\s+[-\x{2013}]\s+[^-]*\bremaster(?:ed)?\b.*$|\s*[[(][^\])]*\bremaster(?:ed)?\b[^\])]*[\])])"),
        QRegularExpression::CaseInsensitiveOption);
    QString bare = title;
    bare.remove(note);
    return bare.trimmed().isEmpty() ? title : bare.trimmed();
}

[[nodiscard]] SongKey keyOf(const QString& title, const QString& artist)
{
    return songKey(withoutRemasterNote(displayTitle(title)), artist);
}

[[nodiscard]] qint64 lengthGap(const LyricsResult& result, qint64 wantedMs)
{
    if (result.durationMs <= 0) {
        return std::numeric_limits<qint64>::max();
    }
    return std::abs(result.durationMs - wantedMs);
}

// The best lyrics in `versions`, which are all of the wanted song: timed ones
// of the right length, else the words of the version closest to it.
[[nodiscard]] LyricsResult bestOf(QList<LyricsResult> versions, qint64 wantedMs)
{
    if (wantedMs > 0) {
        std::stable_sort(versions.begin(), versions.end(), [wantedMs](const LyricsResult& a, const LyricsResult& b) {
            return lengthGap(a, wantedMs) < lengthGap(b, wantedMs);
        });
    }

    const auto timed = std::find_if(versions.cbegin(), versions.cend(), [wantedMs](const LyricsResult& version) {
        return !version.synced.isEmpty() && lyrics::lengthsAgree(version.durationMs, wantedMs);
    });
    if (timed != versions.cend()) {
        return *timed;
    }

    const auto worded = std::find_if(versions.cbegin(), versions.cend(),
                                     [](const LyricsResult& version) { return version.found; });
    if (worded != versions.cend()) {
        LyricsResult words = *worded;
        words.synced.clear();
        return words;
    }
    // Nothing, or an instrumental.
    return versions.value(0);
}

} // namespace

MelometaLyrics::MelometaLyrics(MelometaClient& client, QObject* parent)
    : QObject(parent)
    , m_client(client)
{
}

QFuture<MelometaLyrics::Outcome> MelometaLyrics::find(const LyricsQuery& query)
{
    if (!namesASong(query)) {
        return ready(LyricsResult{});
    }
    return m_client.lyrics(query.title, query.artist, query.durationMs)
        .then(this,
              [this, query](const Result<net::HttpResponse>& answer) -> QFuture<Outcome> {
                  if (!answer && answer.failure().kind != FailureKind::NotFound) {
                      return ready(answer.failure());
                  }
                  if (!answer) {
                      return search(query, std::nullopt);
                  }
                  const LyricsResult exact =
                      readLyrics(QJsonDocument::fromJson(answer.value().body).object()).lyrics;
                  if (!exact.synced.isEmpty() || exact.instrumental) {
                      return ready(exact);
                  }
                  return search(query, exact);
              })
        .unwrap();
}

QFuture<MelometaLyrics::Outcome> MelometaLyrics::search(const LyricsQuery& query,
                                                        const std::optional<LyricsResult>& exact)
{
    const QString title = withoutRemasterNote(displayTitle(query.title));
    return m_client.searchLyrics(title, firstCreditedArtist(query.artist))
        .then(this, [query, exact](const Result<net::HttpResponse>& answer) -> Outcome {
            QList<LyricsResult> versions;
            if (exact) {
                versions.append(*exact);
            }
            if (!answer) {
                return exact && exact->found ? Outcome(*exact) : Outcome(answer.failure());
            }

            const QJsonDocument document = QJsonDocument::fromJson(answer.value().body);
            if (!document.isArray()) {
                return Failure::of(FailureKind::InvalidResponse, QStringLiteral("Lyrics could not be read."));
            }
            const SongKey wanted = keyOf(query.title, query.artist);
            for (const QJsonValue& entry : document.array()) {
                const FoundLyrics found = readLyrics(entry.toObject());
                if (sameSongKeys(wanted, keyOf(found.title, found.artist))) {
                    versions.append(found.lyrics);
                }
            }
            return bestOf(versions, query.durationMs);
        });
}

} // namespace lmp::core::melometa
