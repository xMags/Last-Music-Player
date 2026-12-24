#include "ui/settings/AppLanguageViewModel.h"

#include "core/language/AppLanguage.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QLocale>
#include <QVariantMap>

namespace lmp::ui {

namespace language = core::language;

namespace {

[[nodiscard]] QStringList systemLanguages()
{
    return QLocale::system().uiLanguages();
}

} // namespace

AppLanguageViewModel::AppLanguageViewModel(core::SettingsStore& settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
{
    connect(&m_settings, &core::SettingsStore::changed, this, [this](const QString& key) {
        // An empty key: all of them, after a reset.
        if (key.isEmpty() || key == core::settings::keys::AppLanguage) {
            emit changed();
        }
    });
}

QString AppLanguageViewModel::label() const
{
    const QString choice = m_settings.string(core::settings::keys::AppLanguage);
    const language::AppLanguage shown = language::languageFor(choice, systemLanguages());
    return choice == shown.code ? shown.ownName : tr("Automatic (%1)").arg(shown.ownName);
}

QVariantList AppLanguageViewModel::choices() const
{
    const QString choice = m_settings.string(core::settings::keys::AppLanguage);
    const bool picked = language::languageFor(choice, {}).code == choice;
    QVariantList choices;
    const auto offer = [&choices](const QString& name, const QString& code, bool selected) {
        choices.append(QVariantMap{{QStringLiteral("name"), name},
                                   {QStringLiteral("code"), code},
                                   {QStringLiteral("selected"), selected}});
    };
    offer(tr("Automatic"), language::Automatic, !picked);
    for (const language::AppLanguage& offered : language::appLanguages()) {
        offer(offered.ownName, offered.code, offered.code == choice);
    }
    return choices;
}

bool AppLanguageViewModel::needsRestart() const
{
    const QString choice = m_settings.string(core::settings::keys::AppLanguage);
    return language::languageFor(choice, systemLanguages()).code != language::currentLanguage().code;
}

void AppLanguageViewModel::choose(const QString& code)
{
    m_settings.setString(core::settings::keys::AppLanguage, code);
}

} // namespace lmp::ui
