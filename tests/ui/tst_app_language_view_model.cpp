#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantMap>

#include "core/language/AppLanguage.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "ui/settings/AppLanguageViewModel.h"

using lmp::core::SettingsStore;
using lmp::ui::AppLanguageViewModel;
namespace keys = lmp::core::settings::keys;

namespace {

[[nodiscard]] QStringList selectedNames(const AppLanguageViewModel& model)
{
    QStringList names;
    for (const QVariant& choice : model.choices()) {
        if (choice.toMap().value(QStringLiteral("selected")).toBool()) {
            names.append(choice.toMap().value(QStringLiteral("name")).toString());
        }
    }
    return names;
}

} // namespace

// The App language row. The tests run in English (support/EnglishTexts.cpp).
class AppLanguageViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void offersEveryLanguageInItsOwnName()
    {
        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        const AppLanguageViewModel model(settings);

        QStringList names;
        for (const QVariant& choice : model.choices()) {
            names.append(choice.toMap().value(QStringLiteral("name")).toString());
        }
        QCOMPARE(names, (QStringList{QStringLiteral("Automatic"), QStringLiteral("English"), QStringLiteral("Español"),
                                     QStringLiteral("हिन्दी"), QStringLiteral("العربية"),
                                     QStringLiteral("Português (Brasil)")}));
        QCOMPARE(selectedNames(model), QStringList{QStringLiteral("Automatic")});
        QVERIFY(model.label().startsWith(QStringLiteral("Automatic (")));
    }

    void aPickIsStoredAndWaitsForARestart()
    {
        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        AppLanguageViewModel model(settings);
        const QSignalSpy changed(&model, &AppLanguageViewModel::changed);

        model.choose(QStringLiteral("es"));
        QCOMPARE(settings.string(keys::AppLanguage), QStringLiteral("es"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(model.label(), QStringLiteral("Español"));
        QCOMPARE(selectedNames(model), QStringList{QStringLiteral("Español")});
        QVERIFY(model.needsRestart());

        // Back to the language on screen: nothing to restart for.
        model.choose(QStringLiteral("en"));
        QVERIFY(!model.needsRestart());
    }

    void anUnknownStoredValueCountsAsAutomatic()
    {
        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        settings.setString(keys::AppLanguage, QStringLiteral("tlh"));
        const AppLanguageViewModel model(settings);
        QCOMPARE(selectedNames(model), QStringList{QStringLiteral("Automatic")});
        QVERIFY(model.label().startsWith(QStringLiteral("Automatic (")));
    }

    void aResetGoesBackToAutomatic()
    {
        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        AppLanguageViewModel model(settings);
        model.choose(QStringLiteral("hi"));
        const QSignalSpy changed(&model, &AppLanguageViewModel::changed);

        (void)settings.reset();
        QVERIFY(changed.count() > 0);
        QCOMPARE(settings.string(keys::AppLanguage), QString());
        QCOMPARE(selectedNames(model), QStringList{QStringLiteral("Automatic")});
    }
};

QTEST_GUILESS_MAIN(AppLanguageViewModelTest)
#include "tst_app_language_view_model.moc"
