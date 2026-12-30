#pragma once

#include <QString>
#include <QStringList>
#include <QStringView>

#include <functional>

namespace lmp::core::lyrics {

// How lyrics in another script are said, in Latin letters, the way listeners
// write it themselves: "आज मौसम अच्छा है" is "Aaj mausam accha hai".
//
// Reads Hindi and the languages that share its script, Punjabi, Gujarati,
// Korean, Russian, Ukrainian and Chinese. Scripts that leave out what is said
// (Arabic, Hebrew, Japanese kanji) are left alone: a guess would be wrong.
class Pronunciation {
public:
    // Chinese characters as they are said; the rest of the text stays. Without
    // it Chinese is left alone.
    using ReadChinese = std::function<QString(const QString&)>;

    explicit Pronunciation(ReadChinese readChinese = {});

    // Whether any of a song's lines can be read.
    [[nodiscard]] bool canRead(const QStringList& lines) const;
    // The line as it is said; empty when that is how it is written already.
    [[nodiscard]] QString of(const QString& line) const;

private:
    ReadChinese m_readChinese;
};

// Each reads the words of its own script and leaves everything else as it is.
[[nodiscard]] QString readDevanagari(const QString& text);
[[nodiscard]] QString readHangul(const QString& text);
[[nodiscard]] QString readCyrillic(const QString& text);

} // namespace lmp::core::lyrics
