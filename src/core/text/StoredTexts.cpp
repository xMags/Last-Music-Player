#include "core/text/StoredTexts.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>

namespace lmp::core::text {

namespace {

constexpr const char* kContext = "StoredTexts";

constexpr std::array kStoredTexts{
    QT_TRANSLATE_NOOP("StoredTexts", "Unknown Artist"),
    QT_TRANSLATE_NOOP("StoredTexts", "Unknown artist"),
    QT_TRANSLATE_NOOP("StoredTexts", "Unknown Album"),
    QT_TRANSLATE_NOOP("StoredTexts", "Unknown Genre"),
    QT_TRANSLATE_NOOP("StoredTexts", "Untitled Album"),
    QT_TRANSLATE_NOOP("StoredTexts", "Untitled Playlist"),
    QT_TRANSLATE_NOOP("StoredTexts", "Your hand-picked songs live here."),
    QT_TRANSLATE_NOOP("StoredTexts", "Add songs from your library."),
    QT_TRANSLATE_NOOP("StoredTexts", "Queued while a different account was signed in"),
    QT_TRANSLATE_NOOP("StoredTexts", "Could not resolve this track"),
    QT_TRANSLATE_NOOP("StoredTexts", "Download folder is unavailable"),
    QT_TRANSLATE_NOOP("StoredTexts", "Could not publish the downloaded file"),
    QT_TRANSLATE_NOOP("StoredTexts", "The download was interrupted"),
    QT_TRANSLATE_NOOP("StoredTexts", "Could not write to the download folder"),
    QT_TRANSLATE_NOOP("StoredTexts", "The media server rejected the download"),
};

} // namespace

QString shownText(const QString& stored)
{
    const auto known = std::find_if(kStoredTexts.begin(), kStoredTexts.end(),
                                    [&stored](const char* text) { return stored == QLatin1StringView(text); });
    return known == kStoredTexts.end() ? stored : QCoreApplication::translate(kContext, *known);
}

} // namespace lmp::core::text
