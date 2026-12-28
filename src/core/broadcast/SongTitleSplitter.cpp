#include "core/broadcast/SongTitleSplitter.h"

#include <QStringDecoder>

#include <algorithm>

namespace lmp::core::broadcast {

namespace {

constexpr qsizetype NoteLengthStep = 16;

// Stations write UTF-8 or, the older ones, Latin-1, and do not say which.
[[nodiscard]] QString decoded(const QByteArray& text)
{
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString result = utf8(text);
    return utf8.hasError() ? QString::fromLatin1(text) : result;
}

// What the note says the title is; nothing when it speaks of something else.
[[nodiscard]] std::optional<QString> titleIn(const QByteArray& note)
{
    static const QByteArray opening = QByteArrayLiteral("StreamTitle='");
    const qsizetype found = note.indexOf(opening);
    if (found < 0) {
        return std::nullopt;
    }
    const qsizetype start = found + opening.size();
    // A title may have apostrophes of its own.
    qsizetype end = note.indexOf("';", start);
    if (end < 0) {
        end = note.lastIndexOf('\'');
    }
    return end < start ? QString() : decoded(note.sliced(start, end - start));
}

} // namespace

SongTitleSplitter::SongTitleSplitter(qint64 soundBytes)
    : m_interval(std::max<qint64>(0, soundBytes))
    , m_soundLeft(m_interval)
{
}

QByteArray SongTitleSplitter::split(const QByteArray& arrived)
{
    if (m_interval == 0) {
        return arrived;
    }
    QByteArray sound;
    sound.reserve(arrived.size());
    for (qsizetype at = 0; at < arrived.size();) {
        if (m_soundLeft == 0 && !m_noteLeft) {
            beginNote(static_cast<uchar>(arrived.at(at)) * NoteLengthStep);
            ++at;
            continue;
        }
        const qsizetype wanted = m_noteLeft ? *m_noteLeft : static_cast<qsizetype>(m_soundLeft);
        const qsizetype length = std::min(wanted, arrived.size() - at);
        const QByteArrayView part = QByteArrayView(arrived).sliced(at, length);
        at += length;
        if (!m_noteLeft) {
            sound += part;
            m_soundLeft -= length;
            continue;
        }
        m_note += part;
        *m_noteLeft -= length;
        if (*m_noteLeft == 0) {
            endNote();
        }
    }
    return sound;
}

void SongTitleSplitter::beginNote(qsizetype length)
{
    m_note.clear();
    m_noteLeft = length;
    if (length == 0) {
        endNote();
    }
}

void SongTitleSplitter::endNote()
{
    m_title = titleIn(m_note).value_or(m_title);
    m_noteLeft.reset();
    m_soundLeft = m_interval;
}

} // namespace lmp::core::broadcast
