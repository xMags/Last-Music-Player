#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

namespace lmp::core::broadcast {

// Takes the song titles out of a station's sound. A station that sends them
// puts a note after every so many bytes of sound: one byte with its length, in
// steps of 16, then text such as "StreamTitle='Artist - Song';". Most notes
// are empty, which means that nothing changed.
class SongTitleSplitter {
public:
    // `soundBytes` stand between two notes; 0 for a station that sends none.
    explicit SongTitleSplitter(qint64 soundBytes = 0);

    // The sound in `arrived`, without the notes.
    [[nodiscard]] QByteArray split(const QByteArray& arrived);

    // The latest title, as the station wrote it; empty while it names none.
    [[nodiscard]] const QString& title() const noexcept { return m_title; }

private:
    void beginNote(qsizetype length);
    void endNote();

    qint64 m_interval;
    qint64 m_soundLeft;
    // Of the note being read; none between two notes.
    std::optional<qsizetype> m_noteLeft;
    QByteArray m_note;
    QString m_title;
};

} // namespace lmp::core::broadcast
