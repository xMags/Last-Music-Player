#include "ui/player/LyricsNotesViewModel.h"

#include "core/lyrics/LyricsService.h"
#include "core/model/Track.h"
#include "core/playback/PlayerController.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "ui/player/LyricsViewModel.h"

#include <QtConcurrent>

namespace lmp::ui {

namespace {

const QString kPronunciation = QStringLiteral("pronunciation");

[[nodiscard]] bool hasWords(const QString& state)
{
    return state == QLatin1StringView("synced") || state == QLatin1StringView("plain");
}

} // namespace

LyricsNotesViewModel::LyricsNotesViewModel(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_player(parts.player)
    , m_lyrics(parts.lyrics)
    , m_settings(parts.settings)
    , m_pronunciation(parts.pronunciation)
    , m_findWriters(parts.findWriters)
    , m_wantsPronunciation(parts.settings.boolean(core::settings::keys::LyricsPronunciation, false))
{
    connect(&m_lyrics, &LyricsViewModel::changed, this, &LyricsNotesViewModel::refresh);
}

void LyricsNotesViewModel::setShown(bool shown)
{
    if (shown == m_shown) {
        return;
    }
    m_shown = shown;
    emit shownChanged();
    refresh();
}

void LyricsNotesViewModel::prepareMenu()
{
    m_menu.setItems({{.id = kPronunciation,
                      .label = tr("Pronunciation"),
                      .iconName = m_wantsPronunciation ? QStringLiteral("check") : QString()}});
}

void LyricsNotesViewModel::choose(const QString& id)
{
    if (id != kPronunciation) {
        return;
    }
    m_wantsPronunciation = !m_wantsPronunciation;
    m_settings.setBoolean(core::settings::keys::LyricsPronunciation, m_wantsPronunciation);
    pronounce();
}

void LyricsNotesViewModel::refresh()
{
    if (!m_shown) {
        return;
    }
    readLines();
    askForWriters();
}

void LyricsNotesViewModel::readLines()
{
    QStringList lines;
    if (m_lyrics.state() == QLatin1StringView("synced")) {
        lines = m_lyrics.lines();
    } else if (m_lyrics.state() == QLatin1StringView("plain")) {
        lines = m_lyrics.plain().split(QLatin1Char('\n'));
    }
    if (lines == m_lines) {
        return;
    }
    m_lines = lines;
    m_canPronounce = m_pronunciation.canRead(lines);
    pronounce();
}

void LyricsNotesViewModel::pronounce()
{
    const std::uint64_t request = ++m_linesRequest;
    m_spokenLines.clear();
    emit linesChanged();
    if (!pronounces()) {
        return;
    }

    // The first Chinese song loads a dictionary, which takes a moment.
    QtConcurrent::run([lines = m_lines, pronunciation = m_pronunciation]() {
        QStringList spoken;
        spoken.reserve(lines.size());
        for (const QString& line : lines) {
            spoken.append(pronunciation.of(line));
        }
        return spoken;
    }).then(this, [this, request](const QStringList& spoken) {
        if (request != m_linesRequest) {
            return;
        }
        m_spokenLines = spoken;
        emit linesChanged();
    });
}

void LyricsNotesViewModel::askForWriters()
{
    const std::optional<core::Track>& track = m_player.currentTrack();
    if (!track || !hasWords(m_lyrics.state())) {
        // The next song's words may still be on their way.
        const bool isAnotherSong = !track || core::lyrics::LyricsService::songKey(*track) != m_songKey;
        if (isAnotherSong) {
            m_songKey.clear();
            ++m_writersRequest;
            setWriters({});
        }
        return;
    }
    const QString key = core::lyrics::LyricsService::songKey(*track);
    if (key == m_songKey) {
        return;
    }

    m_songKey = key;
    setWriters({});
    const std::uint64_t request = ++m_writersRequest;
    m_findWriters(*track).then(this, [this, request](const Writers& found) {
        // Without an answer the line is left out: nobody waits for it.
        if (request == m_writersRequest && found) {
            setWriters(found.value().join(QStringLiteral(", ")));
        }
    });
}

void LyricsNotesViewModel::setWriters(const QString& writers)
{
    if (writers == m_writers) {
        return;
    }
    m_writers = writers;
    emit writersChanged();
}

} // namespace lmp::ui
