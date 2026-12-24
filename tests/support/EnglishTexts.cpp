// Linked into every test: the app's texts as a user of the English app
// reads them, with "1 song" and "2 songs" from the plural forms and English
// month names, on any developer's PC.

#include "core/language/AppLanguage.h"

#include <QCoreApplication>
#include <QLocale>

namespace {

void useEnglishTexts()
{
    lmp::core::language::useLanguage(lmp::core::language::appLanguages().constFirst());
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
}

} // namespace

Q_COREAPP_STARTUP_FUNCTION(useEnglishTexts)
