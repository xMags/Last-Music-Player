#pragma once

#include "core/async/Result.h"
#include "core/model/Track.h"

#include <QByteArray>
#include <QFuture>
#include <QHash>
#include <QList>
#include <QString>

#include <deque>
#include <functional>

namespace lmp::core::lyrics {

// A word of a line: when it is sung, and where it stands in the line's text.
struct LyricWord {
    qint64 startMs = 0;
    qint64 endMs = 0;
    qsizetype from = 0;
    qsizetype length = 0;
};

struct LyricLine {
    qint64 timeMs = 0;
    QString text;
    // Empty when the source only knows when the line starts.
    QList<LyricWord> words = {};
};

// What a source knows about a song's lyrics.
struct LyricsResult {
    bool found = false;
    bool instrumental = false;
    QString source;
    QString plain;
    // Sorted by time.
    QList<LyricLine> synced;
    // How long the recording is that the times belong to; 0 when the source
    // doesn't say.
    qint64 durationMs = 0;
};

// Whether lines timed for a recording of one length fit one of the other
// length. An unknown length (0) fits any.
[[nodiscard]] bool lengthsAgree(qint64 firstMs, qint64 secondMs);

// What a lyrics request names. The song's link goes as its server reference
// when it has one; only a web link is ever sent, never a path on this PC.
struct LyricsQuery {
    QString artist;
    QString title;
    QString album;
    qint64 durationMs = 0;
    QString sourceUrl;
    QString sourceReference;
    // An addon's song as this app names it: only that addon can use its id.
    QString addonSongUrl;
};

// "artist=...&title=..." for /v1/music/lyrics, every value percent-encoded.
[[nodiscard]] QString lyricsPathAndQuery(const LyricsQuery& query);

// The query for a song.
[[nodiscard]] LyricsQuery lyricsQueryFor(const Track& track);

// Pure: reads the lyrics answer. Empty or malformed input gives an empty
// result; synced lines are sorted by time.
[[nodiscard]] LyricsResult parseLyrics(const QByteArray& payload);

// As parseLyrics, but an answer that is no lyrics answer at all is a failure.
[[nodiscard]] Result<LyricsResult> readLyricsAnswer(const Result<QByteArray>& answer);

// Pure: the line whose time is the greatest not after `positionMs`; -1
// before the first line or without lines. `lines` is sorted by time.
[[nodiscard]] int activeLineIndex(const QList<LyricLine>& lines, qint64 positionMs);

// Fetches and keeps lyrics. The last 32 answers are kept, keyed by the
// remote scope (whose account or key asked), the song (its web link, else its
// artist and title) and its whole seconds. A failed request is not kept, so a
// retry asks again. Not thread-safe: used on the GUI thread.
class LyricsService {
public:
    static constexpr std::size_t CacheCapacity = 32;

    // Sends the request for the current scope; a failure when there is none.
    using Fetch = std::function<QFuture<Result<LyricsResult>>(const LyricsQuery&)>;
    // The current remote scope; empty when nothing remote is available.
    using Scope = std::function<QString()>;

    LyricsService(Fetch fetch, Scope scope);

    // Whether there is a scope to ask in (an account, a key or an addon).
    [[nodiscard]] bool available() const;
    [[nodiscard]] QFuture<Result<LyricsResult>> lyricsFor(const Track& track);
    void clear();

    // Tells songs apart: the web link, else the artist, title and whole seconds.
    [[nodiscard]] static QString songKey(const Track& track);

private:
    void store(const QString& key, const LyricsResult& lyrics);

    Fetch m_fetch;
    Scope m_scope;
    QHash<QString, LyricsResult> m_cache;
    std::deque<QString> m_order;
};

} // namespace lmp::core::lyrics
