#pragma once

#include <QString>

// Texts the app itself writes into the library, the download list and
// catalogue items: "Unknown Artist" for a file without tags, a new
// playlist's line, why a download failed. They are stored, compared and
// grouped in English whatever language the app speaks, so data written in
// one language works in every other. Only what the screen shows is
// translated.
namespace lmp::core::text {

// `stored` in the app's language when it is one of those texts, else as it is.
[[nodiscard]] QString shownText(const QString& stored);

} // namespace lmp::core::text
