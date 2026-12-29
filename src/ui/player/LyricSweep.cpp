#include "ui/player/LyricSweep.h"

#include <QTextLayout>
#include <QTextOption>

#include <algorithm>

namespace lmp::ui {

LyricSweep::LyricSweep(QObject* parent)
    : QObject(parent)
{
}

void LyricSweep::setLyrics(LyricsViewModel* lyrics)
{
    if (m_lyrics == lyrics) {
        return;
    }
    m_lyrics = lyrics;
    forgetPlaces();
}

void LyricSweep::setLine(int line)
{
    if (m_line == line) {
        return;
    }
    m_line = line;
    forgetPlaces();
}

void LyricSweep::setText(const QString& text)
{
    if (m_text == text) {
        return;
    }
    m_text = text;
    forgetPlaces();
}

void LyricSweep::setFont(const QFont& font)
{
    if (m_font == font) {
        return;
    }
    m_font = font;
    forgetPlaces();
}

void LyricSweep::setWidth(qreal width)
{
    if (qFuzzyCompare(m_width, width)) {
        return;
    }
    m_width = width;
    forgetPlaces();
}

void LyricSweep::setAlignedRight(bool alignedRight)
{
    if (m_alignedRight == alignedRight) {
        return;
    }
    m_alignedRight = alignedRight;
    forgetPlaces();
}

void LyricSweep::forgetPlaces()
{
    m_isPlaced = false;
    emit placed();
}

void LyricSweep::placeWords()
{
    m_isPlaced = true;
    m_places.clear();
    const QList<core::lyrics::LyricWord> words = m_lyrics->wordsOf(m_line);

    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    option.setUseDesignMetrics(true);
    QTextLayout layout(m_text, m_font);
    layout.setTextOption(option);
    layout.beginLayout();
    for (QTextLine row = layout.createLine(); row.isValid(); row = layout.createLine()) {
        row.setLineWidth(m_width);
    }
    layout.endLayout();

    for (const core::lyrics::LyricWord& word : words) {
        const QTextLine row = layout.lineForTextPosition(static_cast<int>(word.from));
        if (!row.isValid() || word.from + word.length > m_text.size()) {
            continue;
        }
        const qreal start = row.cursorToX(static_cast<int>(word.from));
        const qreal end = row.cursorToX(static_cast<int>(word.from + word.length));
        // From the row's own left edge to the side the line stands at.
        const QRectF shown = row.naturalTextRect();
        const qreal shift = (m_alignedRight ? m_width - shown.width() : 0) - shown.left();
        m_places.append(Place{word, row.lineNumber(), std::min(start, end) + shift, std::max(start, end) + shift});
    }
}

void LyricSweep::follow()
{
    if (!m_lyrics) {
        return;
    }
    if (!m_isPlaced) {
        placeWords();
    }
    const qint64 songMs = m_lyrics->songTimeMs();
    const auto next = std::find_if(m_places.cbegin(), m_places.cend(),
                                   [songMs](const Place& place) { return place.word.startMs > songMs; });
    if (next == m_places.cbegin()) {
        m_row = -1;
        m_share = 0;
        emit moved();
        return;
    }
    const Place& place = *std::prev(next);
    const qint64 lengthMs = std::max<qint64>(1, place.word.endMs - place.word.startMs);
    m_row = place.row;
    m_wordLeft = place.left;
    m_wordRight = place.right;
    m_share = std::clamp(static_cast<qreal>(songMs - place.word.startMs) / static_cast<qreal>(lengthMs), 0.0, 1.0);
    emit moved();
}

} // namespace lmp::ui
