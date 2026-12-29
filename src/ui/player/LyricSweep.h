#pragma once

#include <QFont>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include "core/lyrics/LyricsService.h"
#include "ui/player/LyricsViewModel.h"

namespace lmp::ui {

// Where the light stands in the sung line of the full-screen lyrics: the row and the word
// it is in, and how far through that word. The shader (lyricsweep.frag) draws from this.
//
// The words are placed by laying the line out as the Text that shows it does: the same
// font, width and side.
class LyricSweep : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(lmp::ui::LyricsViewModel* lyrics READ lyrics WRITE setLyrics NOTIFY placed REQUIRED FINAL)
    Q_PROPERTY(int line READ line WRITE setLine NOTIFY placed REQUIRED FINAL)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY placed REQUIRED FINAL)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY placed REQUIRED FINAL)
    Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY placed REQUIRED FINAL)
    Q_PROPERTY(bool alignedRight READ alignedRight WRITE setAlignedRight NOTIFY placed REQUIRED FINAL)

    // -1 before the first word.
    Q_PROPERTY(int row READ row NOTIFY moved FINAL)
    Q_PROPERTY(qreal wordLeft READ wordLeft NOTIFY moved FINAL)
    Q_PROPERTY(qreal wordRight READ wordRight NOTIFY moved FINAL)
    // How much of the word is sung, 0 to 1.
    Q_PROPERTY(qreal share READ share NOTIFY moved FINAL)
    // The line reads from right to left.
    Q_PROPERTY(bool rightToLeft READ rightToLeft NOTIFY placed FINAL)

public:
    explicit LyricSweep(QObject* parent = nullptr);

    [[nodiscard]] LyricsViewModel* lyrics() const { return m_lyrics; }
    void setLyrics(LyricsViewModel* lyrics);
    [[nodiscard]] int line() const { return m_line; }
    void setLine(int line);
    [[nodiscard]] QString text() const { return m_text; }
    void setText(const QString& text);
    [[nodiscard]] QFont font() const { return m_font; }
    void setFont(const QFont& font);
    [[nodiscard]] qreal width() const { return m_width; }
    void setWidth(qreal width);
    [[nodiscard]] bool alignedRight() const { return m_alignedRight; }
    void setAlignedRight(bool alignedRight);

    [[nodiscard]] int row() const { return m_row; }
    [[nodiscard]] qreal wordLeft() const { return m_wordLeft; }
    [[nodiscard]] qreal wordRight() const { return m_wordRight; }
    [[nodiscard]] qreal share() const { return m_share; }
    [[nodiscard]] bool rightToLeft() const { return m_text.isRightToLeft(); }

    // Moves the light to where the song is now.
    Q_INVOKABLE void follow();

signals:
    void placed();
    void moved();

private:
    struct Place {
        core::lyrics::LyricWord word;
        int row = 0;
        qreal left = 0;
        qreal right = 0;
    };

    // The places are worked out again when next needed.
    void forgetPlaces();
    void placeWords();

    QPointer<LyricsViewModel> m_lyrics;
    int m_line = -1;
    QString m_text;
    QFont m_font;
    qreal m_width = 0;
    bool m_alignedRight = false;

    bool m_isPlaced = false;
    QList<Place> m_places;
    int m_row = -1;
    qreal m_wordLeft = 0;
    qreal m_wordRight = 0;
    qreal m_share = 0;
};

} // namespace lmp::ui
