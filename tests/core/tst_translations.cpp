#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTest>
#include <QXmlStreamReader>

#include "core/language/AppLanguage.h"

namespace {

struct Message {
    QString source;
    // One, or one for each plural form.
    QStringList translations;
    bool counted = false;
};

[[nodiscard]] QList<Message> messagesIn(const QString& path)
{
    QFile file(path);
    QList<Message> messages;
    if (!file.open(QIODevice::ReadOnly)) {
        return messages;
    }
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement) {
            continue;
        }
        if (xml.name() == QLatin1StringView("message")) {
            messages.append(Message{.counted = xml.attributes().value(QLatin1StringView("numerus"))
                                        == QLatin1StringView("yes")});
        } else if (xml.name() == QLatin1StringView("source")) {
            messages.last().source = xml.readElementText();
        } else if (xml.name() == QLatin1StringView("numerusform")) {
            messages.last().translations.append(xml.readElementText());
        } else if (xml.name() == QLatin1StringView("translation") && !messages.last().counted) {
            messages.last().translations.append(xml.readElementText());
        }
    }
    return xml.hasError() ? QList<Message>() : messages;
}

// "%1", "%2" and "%n", each once.
[[nodiscard]] QSet<QString> placeholders(const QString& text)
{
    static const QRegularExpression pattern(QStringLiteral("%(?:[1-9]|n)"));
    QSet<QString> found;
    for (const QRegularExpressionMatch& match : pattern.globalMatch(text)) {
        found.insert(match.captured());
    }
    return found;
}

// Arabic has a form of its own for none, one and two, which says the number
// in words ("two songs" is one word).
[[nodiscard]] bool mayLeaveOutTheCount(const QString& language, qsizetype form)
{
    return language == QLatin1StringView("ar") && form < 3;
}

} // namespace

// The files in translations/: a wrong placeholder shows "%1" to the user or
// loses a name, so it fails; a text without a translation shows in English
// and is only reported.
class TranslationsTest : public QObject {
    Q_OBJECT

private slots:
    void everyLanguageHasItsFile_data()
    {
        QTest::addColumn<QString>("language");
        for (const lmp::core::language::AppLanguage& offered : lmp::core::language::appLanguages()) {
            QTest::newRow(qPrintable(offered.code)) << offered.code;
        }
    }

    void everyLanguageHasItsFile()
    {
        QFETCH(const QString, language);
        const QList<Message> messages =
            messagesIn(QDir(QStringLiteral(LMP_TRANSLATIONS_FOLDER)).filePath(language + QStringLiteral(".ts")));
        QVERIFY(!messages.isEmpty());

        QStringList missing;
        for (const Message& message : messages) {
            if (message.translations.isEmpty() || message.translations.contains(QString())) {
                missing.append(message.source);
                continue;
            }
            checkPlaceholders(language, message);
        }
        if (!missing.isEmpty()) {
            qWarning().noquote() << missing.size() << "texts without a translation in" << language << ":\n "
                                 << missing.join(QStringLiteral("\n  "));
        }
    }

private:
    static void checkPlaceholders(const QString& language, const Message& message)
    {
        const QSet<QString> wanted = placeholders(message.source);
        for (qsizetype form = 0; form < message.translations.size(); ++form) {
            QSet<QString> found = placeholders(message.translations.at(form));
            if (message.counted && mayLeaveOutTheCount(language, form)) {
                found.insert(QStringLiteral("%n"));
            }
            if (found != wanted) {
                QTest::qFail(qPrintable(QStringLiteral("Placeholders differ: \"%1\" and \"%2\"")
                                            .arg(message.source, message.translations.at(form))),
                             __FILE__, __LINE__);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TranslationsTest)
#include "tst_translations.moc"
