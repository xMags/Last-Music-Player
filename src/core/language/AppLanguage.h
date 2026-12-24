#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// The languages the app speaks. English is written in the code; the others
// are the files in translations/, built into the program as resources.
namespace lmp::core::language {

struct AppLanguage {
    // As in the file's name: "es", "pt_BR".
    QString code;
    // In the language itself, as the Settings row lists it.
    QString ownName;
    Qt::LayoutDirection direction = Qt::LeftToRight;
    // Letters join or form clusters: space between them, as headings and
    // small capital labels have, would tear words apart.
    bool joinsLetters = false;
};

// The stored choice that follows Windows.
inline constexpr QLatin1StringView Automatic{""};

// English first.
[[nodiscard]] const QList<AppLanguage>& appLanguages();

// The first of the system's languages ("es-MX", "pt-PT", best first) the
// app speaks, whatever the country; English when it speaks none.
[[nodiscard]] AppLanguage bestLanguage(const QStringList& systemLanguages);

// The language of a stored choice: the chosen one, or the best for the
// system when the choice is Automatic or names no language of the app.
[[nodiscard]] AppLanguage languageFor(const QString& storedChoice, const QStringList& systemLanguages);

// Loads the language's texts into the application and makes it the current
// one. Before the first text is made: texts already made stay as they are.
void useLanguage(const AppLanguage& language);

// The language in use; English until useLanguage.
[[nodiscard]] const AppLanguage& currentLanguage();

} // namespace lmp::core::language
