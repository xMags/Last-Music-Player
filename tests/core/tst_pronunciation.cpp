#include <QObject>
#include <QString>
#include <QTest>

#include "core/lyrics/Pronunciation.h"

using lmp::core::lyrics::Pronunciation;

class PronunciationTest : public QObject {
    Q_OBJECT

private slots:
    void readsLinesAsTheyAreSaid_data();
    void readsLinesAsTheyAreSaid();
    void leavesAloneWhatItCannotRead_data();
    void leavesAloneWhatItCannotRead();
    void chineseNeedsAReader();
    void aSongIsReadWhenAnyLineCanBe();
};

void PronunciationTest::readsLinesAsTheyAreSaid_data()
{
    QTest::addColumn<QString>("written");
    QTest::addColumn<QString>("said");

    // The silent "a", at the end of a word and inside it.
    QTest::newRow("hindi weather") << "आज मौसम अच्छा है" << "Aaj mausam accha hai";
    QTest::newRow("hindi inner") << "चलते समझना लड़की बचपन" << "Chalte samajhna ladki bachpan";
    QTest::newRow("hindi kept") << "सुबह ज़िंदगी कमल मोहब्बत" << "Subah zindagi kamal mohabbat";
    QTest::newRow("hindi clusters") << "मित्र दोस्त प्यार ज्ञान सच्चा" << "Mitra dost pyaar gyaan saccha";
    QTest::newRow("hindi long vowels") << "दूर तू पानी गीत हवा" << "Door tu paani geet hava";
    QTest::newRow("hindi glides") << "जाए गए दीये हुए" << "Jaaye gaye diye hue";
    QTest::newRow("hindi nasal") << "नहीं हाँ रंग लंबा में" << "Nahin haan rang lamba mein";
    QTest::newRow("hindi h") << "रहना कहना जगह" << "Rehna kehna jagah";
    QTest::newRow("hindi numbers") << "२४ घर।" << "24 ghar.";
    QTest::newRow("hindi and english") << "Party मेरे घर" << "Party mere ghar";
    QTest::newRow("punjabi") << "ਅੱਜ ਮੌਸਮ ਚੰਗਾ ਹੈ" << "Aj mausam changa hai";
    QTest::newRow("gujarati") << "આજે હવામાન સારું છે" << "Aaje havaamaan saarun chhe";

    QTest::newRow("korean") << "오늘 날씨가 좋아요" << "Oneul nalssiga joayo";
    QTest::newRow("korean carried") << "음악을 들어요" << "Eumageul deureoyo";
    QTest::newRow("korean nasal") << "감사합니다" << "Gamsahamnida";
    QTest::newRow("korean l") << "사랑해 몰라 신라" << "Saranghae molla silla";
    QTest::newRow("korean h") << "좋다" << "Jota";

    QTest::newRow("russian") << "Сегодня хорошая погода" << "Segodnya khoroshaya pogoda";
    QTest::newRow("russian ye") << "Ещё моё, поехали" << "Yeshchyo moyo, poyekhali";
    QTest::newRow("ukrainian") << "Її книга" << "Yiyi kniga";
}

void PronunciationTest::readsLinesAsTheyAreSaid()
{
    QFETCH(QString, written);
    QFETCH(QString, said);
    QCOMPARE(Pronunciation().of(written), said);
}

void PronunciationTest::leavesAloneWhatItCannotRead_data()
{
    QTest::addColumn<QString>("line");
    QTest::newRow("latin") << "Bonjour, ça va ?";
    QTest::newRow("arabic") << "الطقس جميل اليوم";
    QTest::newRow("japanese") << "今日はいい天気です";
    QTest::newRow("empty") << "";
    QTest::newRow("notes") << "♪ ♪";
}

void PronunciationTest::leavesAloneWhatItCannotRead()
{
    QFETCH(QString, line);
    const Pronunciation pronunciation([](const QString&) { return QStringLiteral("read"); });
    QVERIFY(!pronunciation.canRead({line}));
    QCOMPARE(pronunciation.of(line), QString());
}

void PronunciationTest::chineseNeedsAReader()
{
    const QString line = QStringLiteral("你好");
    QCOMPARE(Pronunciation().of(line), QString());
    const Pronunciation pronunciation([](const QString& text) {
        return QString(text).replace(QStringLiteral("你好"), QStringLiteral("nǐ hǎo"));
    });
    QCOMPARE(pronunciation.of(line), QStringLiteral("Nǐ hǎo"));
}

void PronunciationTest::aSongIsReadWhenAnyLineCanBe()
{
    const Pronunciation pronunciation;
    QVERIFY(pronunciation.canRead({QStringLiteral("Hello"), QStringLiteral("मेरे घर")}));
    QVERIFY(!pronunciation.canRead({QStringLiteral("Hello"), QString()}));
    // One kana makes it a Japanese song.
    const Pronunciation withChinese([](const QString& text) { return text; });
    QVERIFY(!withChinese.canRead({QStringLiteral("天気"), QStringLiteral("です")}));
}

QTEST_GUILESS_MAIN(PronunciationTest)
#include "tst_pronunciation.moc"
