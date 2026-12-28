#pragma once

#include <QString>
#include <QStringList>

namespace lmp::ui {

// The picture of a country by its two-letter code, as "<folder>/<name>" below
// ":/placeholderart": its best-known city. Empty for a country without one.
[[nodiscard]] QString countryPicture(const QString& code);

// The codes of all countries with a picture.
[[nodiscard]] QStringList countriesWithPicture();

} // namespace lmp::ui
