#include "core/language/AppLanguage.h"

#include <QCoreApplication>
#include <QLocale>
#include <QLoggingCategory>
#include <QTranslator>

#include <algorithm>

namespace lmp::core::language {

namespace {

Q_LOGGING_CATEGORY(lcLanguage, "lmp.language")

const QString kEnglish = QStringLiteral("en");
const QString kTranslatorName = QStringLiteral("AppLanguage");

[[nodiscard]] AppLanguage& current()
{
    static AppLanguage language = appLanguages().constFirst();
    return language;
}

// "pt" of "pt-PT" and "pt_BR".
[[nodiscard]] QString withoutCountry(const QString& code)
{
    return code.section(QLatin1Char('-'), 0, 0).section(QLatin1Char('_'), 0, 0).toLower();
}

// The application owns the translator; the one installed last is asked first.
void installTexts(const QString& code)
{
    auto* translator = new QTranslator(QCoreApplication::instance());
    translator->setObjectName(kTranslatorName);
    if (!translator->load(QStringLiteral(":/i18n/%1.qm").arg(code))) {
        qCWarning(lcLanguage) << "No texts for" << code;
        delete translator;
        return;
    }
    QCoreApplication::installTranslator(translator);
}

// A deleted translator is no longer asked.
void removeTexts()
{
    qDeleteAll(QCoreApplication::instance()->findChildren<QTranslator*>(kTranslatorName));
}

// Dates and numbers as Windows writes them, unless Windows speaks another
// language than the app: then the app language's own names and forms, with
// the habits of the user's country where that language has them.
[[nodiscard]] QLocale formatsFor(const QString& code)
{
    const QLocale system = QLocale::system();
    const QLocale::Language language = QLocale(code).language();
    if (system.language() == language) {
        return system;
    }
    // The app's counts use the digits 0 to 9, and so do the Emirates.
    return language == QLocale::Arabic ? QLocale(language, QLocale::UnitedArabEmirates)
                                       : QLocale(language, system.territory());
}

} // namespace

const QList<AppLanguage>& appLanguages()
{
    static const QList<AppLanguage> languages{
        {.code = kEnglish, .ownName = QStringLiteral("English")},
        {.code = QStringLiteral("es"), .ownName = QStringLiteral("Español")},
        {.code = QStringLiteral("hi"), .ownName = QStringLiteral("हिन्दी"), .joinsLetters = true},
        {.code = QStringLiteral("ar"),
         .ownName = QStringLiteral("العربية"),
         .direction = Qt::RightToLeft,
         .joinsLetters = true},
        {.code = QStringLiteral("pt_BR"), .ownName = QStringLiteral("Português (Brasil)")},
    };
    return languages;
}

AppLanguage bestLanguage(const QStringList& systemLanguages)
{
    for (const QString& wanted : systemLanguages) {
        for (const AppLanguage& offered : appLanguages()) {
            if (withoutCountry(offered.code) == withoutCountry(wanted)) {
                return offered;
            }
        }
    }
    return appLanguages().constFirst();
}

AppLanguage languageFor(const QString& storedChoice, const QStringList& systemLanguages)
{
    const QList<AppLanguage>& offered = appLanguages();
    const auto chosen = std::find_if(offered.begin(), offered.end(), [&storedChoice](const AppLanguage& language) {
        return language.code == storedChoice;
    });
    return chosen == offered.end() ? bestLanguage(systemLanguages) : *chosen;
}

void useLanguage(const AppLanguage& language)
{
    removeTexts();
    // The English file holds only the plural forms. It also answers for a
    // counted text another language does not have yet.
    installTexts(kEnglish);
    if (language.code != kEnglish) {
        installTexts(language.code);
    }
    QLocale::setDefault(formatsFor(language.code));
    current() = language;
}

const AppLanguage& currentLanguage()
{
    return current();
}

} // namespace lmp::core::language
