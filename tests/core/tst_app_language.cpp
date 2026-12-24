#include <QCoreApplication>
#include <QLocale>
#include <QTest>
#include <QTranslator>

#include "core/catalog/ContentLanguages.h"
#include "core/catalog/CountryNames.h"
#include "core/language/AppLanguage.h"
#include "core/text/StoredTexts.h"

using namespace lmp::core;

// Which language the app speaks, and that its texts are in the program.
class AppLanguageTest : public QObject {
    Q_OBJECT

private slots:
    void findsTheBestSystemLanguage_data()
    {
        QTest::addColumn<QStringList>("system");
        QTest::addColumn<QString>("expected");

        QTest::newRow("exact") << QStringList{QStringLiteral("hi-IN")} << QStringLiteral("hi");
        QTest::newRow("another country") << QStringList{QStringLiteral("es-MX")} << QStringLiteral("es");
        QTest::newRow("Portugal") << QStringList{QStringLiteral("pt-PT")} << QStringLiteral("pt_BR");
        QTest::newRow("with a script") << QStringList{QStringLiteral("ar-Arab-EG")} << QStringLiteral("ar");
        QTest::newRow("underscore") << QStringList{QStringLiteral("pt_BR")} << QStringLiteral("pt_BR");
        QTest::newRow("first the app speaks")
            << QStringList{QStringLiteral("de-DE"), QStringLiteral("ar-EG"), QStringLiteral("es-ES")}
            << QStringLiteral("ar");
        QTest::newRow("English before Spanish")
            << QStringList{QStringLiteral("en-IN"), QStringLiteral("es-ES")} << QStringLiteral("en");
        QTest::newRow("none") << QStringList{QStringLiteral("de-DE"), QStringLiteral("est")} << QStringLiteral("en");
        QTest::newRow("nothing listed") << QStringList{} << QStringLiteral("en");
    }

    void findsTheBestSystemLanguage()
    {
        QFETCH(const QStringList, system);
        QFETCH(const QString, expected);
        QCOMPARE(language::bestLanguage(system).code, expected);
    }

    void aStoredChoiceWinsUnlessUnknown()
    {
        const QStringList spanish{QStringLiteral("es-ES")};
        QCOMPARE(language::languageFor(QStringLiteral("hi"), spanish).code, QStringLiteral("hi"));
        QCOMPARE(language::languageFor(QStringLiteral("en"), spanish).code, QStringLiteral("en"));
        for (const QString& stored : {QString(language::Automatic), QStringLiteral("xx"), QStringLiteral("pt"),
                                      QStringLiteral("../en")}) {
            QCOMPARE(language::languageFor(stored, spanish).code, QStringLiteral("es"));
        }
    }

    void onlyArabicReadsFromTheRight()
    {
        for (const language::AppLanguage& offered : language::appLanguages()) {
            QCOMPARE(offered.direction == Qt::RightToLeft, offered.code == QLatin1StringView("ar"));
        }
    }

    void everyLanguageIsInTheProgram()
    {
        for (const language::AppLanguage& offered : language::appLanguages()) {
            QTranslator texts;
            QVERIFY2(texts.load(QStringLiteral(":/i18n/%1.qm").arg(offered.code)), qPrintable(offered.code));
        }
    }

    // Leaves the application in English again, for the tests after it.
    void loadsTheChosenLanguage()
    {
        const auto songs = [](int count) {
            return QCoreApplication::translate("LibraryGroups", "%n song(s)", nullptr, count);
        };
        QCOMPARE(songs(1), QStringLiteral("1 song"));
        QCOMPARE(songs(2), QStringLiteral("2 songs"));

        language::useLanguage(language::languageFor(QStringLiteral("es"), {}));
        QCOMPARE(language::currentLanguage().code, QStringLiteral("es"));
        QCOMPARE(QLocale().language(), QLocale::Spanish);
        QCOMPARE(songs(1), QStringLiteral("1 canción"));
        QCOMPARE(songs(2), QStringLiteral("2 canciones"));
        QCOMPARE(catalog::countryName(QStringLiteral("US")), QStringLiteral("Estados Unidos"));

        language::useLanguage(language::languageFor(QStringLiteral("ar"), {}));
        QCOMPARE(songs(2), QStringLiteral("أغنيتان"));
        QCOMPARE(songs(5), QStringLiteral("5 أغانٍ"));
        QCOMPARE(songs(11), QStringLiteral("11 أغنية"));

        language::useLanguage(language::languageFor(QStringLiteral("en"), {}));
        QCOMPARE(songs(1), QStringLiteral("1 song"));
        QCOMPARE(catalog::countryName(QStringLiteral("US")), QStringLiteral("United States"));
    }

    // The library stores its stand-ins in English; only the screen changes.
    void storedTextsAreTranslatedWhenShown()
    {
        QCOMPARE(text::shownText(QStringLiteral("Unknown Artist")), QStringLiteral("Unknown Artist"));
        language::useLanguage(language::languageFor(QStringLiteral("pt_BR"), {}));
        QCOMPARE(text::shownText(QStringLiteral("Unknown Artist")), QStringLiteral("Artista desconhecido"));
        QCOMPARE(text::shownText(QStringLiteral("Unknown Mortal Orchestra")),
                 QStringLiteral("Unknown Mortal Orchestra"));
        QCOMPARE(text::shownText(QString()), QString());
        language::useLanguage(language::languageFor(QStringLiteral("en"), {}));
    }

    void countriesAreNamedAsBefore()
    {
        for (char16_t first = u'A'; first <= u'Z'; ++first) {
            for (char16_t second = u'A'; second <= u'Z'; ++second) {
                const QString code = QString(QChar(first)) + QChar(second);
                const QLocale::Territory territory = QLocale::codeToTerritory(code);
                const QString expected =
                    territory == QLocale::AnyTerritory ? QString() : QLocale::territoryToString(territory);
                QCOMPARE(catalog::countryName(code), expected);
            }
        }
        QCOMPARE(catalog::regionDisplayName(QStringLiteral("in")), QStringLiteral("India"));
        QCOMPARE(catalog::regionDisplayName(QStringLiteral("zz")), QStringLiteral("ZZ"));
    }
};

QTEST_GUILESS_MAIN(AppLanguageTest)
#include "tst_app_language.moc"
