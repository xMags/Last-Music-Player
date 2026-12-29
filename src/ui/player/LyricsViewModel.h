#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <QFuture>

#include <cstdint>
#include <functional>
#include <optional>

#include "core/addon/SongTimeline.h"
#include "core/lyrics/LyricsService.h"
#include "core/lyrics/WordTiming.h"
#include "ui/player/SmoothPosition.h"

namespace lmp::core {
class PlayerController;
} // namespace lmp::core

namespace lmp::ui {

// The lyrics of the playing song (`App.lyrics`), shown in the queue rail's
// Lyrics tab and in the full-screen player. A song is asked for once it has
// played for 350 ms, so skipping through songs sends one request. Synced
// lines follow playback with a 200 ms lead, so a line lights as it starts;
// clicking one seeks there. Lines timed for a version of another length than
// the one playing are shown without their times while the right version is
// asked for. In a video with talking around the song, the lines keep to the
// song. A failed request is remembered for the song
// until Retry; another song asks afresh.
//
// Lives on the GUI thread; answers for a song no longer playing are dropped.
class LyricsViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.lyrics")

    // "idle" (nothing plays), "loading", "synced", "plain", "instrumental",
    // "missing" (no lyrics found), "failed", "unavailable" (no account or
    // key to ask with, in a source that would ask online).
    Q_PROPERTY(QString state READ state NOTIFY changed FINAL)
    Q_PROPERTY(QStringList lines READ lines NOTIFY changed FINAL)
    Q_PROPERTY(QString plain READ plain NOTIFY changed FINAL)
    // The synced line playing now; -1 before the first.
    Q_PROPERTY(int activeLine READ activeLine NOTIFY activeLineChanged FINAL)
    // The line that a stretch without singing leads to, while it lasts; else -1.
    Q_PROPERTY(int waitingLine READ waitingLine NOTIFY activeLineChanged FINAL)
    // The playing song's title, for the "missing" notice.
    Q_PROPERTY(QString songTitle READ songTitle NOTIFY changed FINAL)

public:
    static constexpr int DebounceMs = 350;
    static constexpr qint64 LeadMs = 200;

    // The lyrics saved with a song on this PC (a download's), read off the
    // GUI thread; empty when it has none.
    using SavedLyrics = std::function<QFuture<std::optional<core::lyrics::LyricsResult>>(const core::Track&)>;

    // Whether the music source fetches lyrics online once it has an account
    // or key. False in Offline mode, where a song's only lyrics are the ones
    // saved with it: a song without them is "missing", not "unavailable".
    using FetchesOnline = std::function<bool()>;

    // Both outlive the view model. Saved lyrics, when given, come first:
    // they need no network and show in Offline mode too. Without
    // `fetchesOnline` the source is taken to fetch online.
    LyricsViewModel(core::PlayerController& player, core::lyrics::LyricsService& lyrics, SavedLyrics saved = {},
                    FetchesOnline fetchesOnline = {}, QObject* parent = nullptr);

    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QStringList lines() const;
    [[nodiscard]] QString plain() const { return m_result.plain; }
    [[nodiscard]] int activeLine() const { return m_activeLine; }
    [[nodiscard]] int waitingLine() const { return m_waitingLine; }
    [[nodiscard]] QString songTitle() const { return m_songTitle; }

    // The place in the song at this moment, in the time its lines count in. The
    // player reports its position twice a second; between reports this goes on.
    [[nodiscard]] qint64 songTimeMs() const;
    // The words of a line and when they are sung; none for a line there is not.
    [[nodiscard]] QList<core::lyrics::LyricWord> wordsOf(int line) const;

    // How much of the current wait is over, 0 to 1, and what is left of it.
    Q_INVOKABLE qreal waitShare() const;
    Q_INVOKABLE int waitLeftMs() const;

    Q_INVOKABLE void seekToLine(int index);
    Q_INVOKABLE void retry();
    // Asks again for the playing song: the account or key changed.
    void reload();
    // Which parts of the playing recording are the song.
    void setTimeline(const core::addon::SongTimeline& timeline);

signals:
    void changed();
    void activeLineChanged();
    // The player reported where it is; also after a seek while paused.
    void positionReported();

private:
    void onTrackChanged();
    void load();
    void loadOnline(const core::Track& track, std::uint64_t request, const QString& key);
    void show(const core::lyrics::LyricsResult& result);
    // The lines follow playback only when their times fit the version playing.
    void showTimedLyrics();
    void onDurationChanged();
    [[nodiscard]] bool timesFit() const;
    // The lines are timed for the song alone, not for the whole recording.
    [[nodiscard]] bool countsSongTime() const;
    [[nodiscard]] qint64 songLengthMs() const;
    void askForLength(qint64 lengthMs);
    // Nothing can be asked for: "unavailable", or "missing" in a source that
    // never asks online.
    void showNothingToAsk();
    void followPosition();
    void markPosition();
    // Lights the line of this moment, and comes back when the next one begins.
    void lightLine();
    [[nodiscard]] const core::lyrics::LyricWait* waitAt(qint64 songMs) const;
    void wakeAtNextChange(qint64 songMs);
    void setState(const QString& state);

    core::PlayerController& m_player;
    core::lyrics::LyricsService& m_lyrics;
    SavedLyrics m_saved;
    FetchesOnline m_fetchesOnline;
    QTimer m_debounce;
    std::uint64_t m_request = 0;
    // The song shown, by its lyrics key; and the one whose request failed.
    QString m_songKey;
    QString m_failedKey;
    QString m_songTitle;
    QString m_state = QStringLiteral("idle");
    core::lyrics::LyricsResult m_result;
    core::addon::SongTimeline m_timeline;
    int m_activeLine = -1;
    int m_waitingLine = -1;
    QList<core::lyrics::LyricWait> m_waits;
    SmoothPosition m_position;
    QTimer m_nextChange;
    // The playing length last asked for; 0 when none was.
    qint64 m_askedLengthMs = 0;
};

} // namespace lmp::ui
