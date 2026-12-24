#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QTest>

#include "core/melometa/DailyLists.h"
#include "core/melometa/ListsAddress.h"
#include "core/melometa/ListsIndex.h"
#include "core/melometa/SongList.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::melometa::ListsAddressVariable;
using lmp::core::melometa::ListsHost;
using lmp::core::melometa::ListsIndex;
using lmp::core::melometa::listsAddress;
using lmp::core::melometa::listsFolderUrl;
using lmp::core::melometa::parseListsIndex;

namespace {

const QString kHash = QString(64, QLatin1Char('a'));
const QString kDaily = QStringLiteral("daily");
const QString kSongs = QStringLiteral("songs");
const QString kCountries = QStringLiteral("countries");

[[nodiscard]] QJsonObject file(const QString& path, qint64 bytes = 100, const QString& sha256 = kHash)
{
    return {{QStringLiteral("path"), path}, {QStringLiteral("sha256"), sha256}, {QStringLiteral("bytes"), bytes}};
}

[[nodiscard]] QJsonObject indexOfFiles()
{
    return {{QStringLiteral("format"), 1},
            {QStringLiteral("made"), QStringLiteral("2026-12-24")},
            {kDaily, file(QStringLiteral("daily-0123456789ab.json"))},
            {kSongs, file(QStringLiteral("songs-0123456789ab.bin"))},
            {kCountries, QJsonObject{{QStringLiteral("in"), file(QStringLiteral("countries/in-0123456789ab.json"))}}}};
}

[[nodiscard]] Result<ListsIndex> parsed(const QJsonObject& index)
{
    return parseListsIndex(QJsonDocument(index).toJson());
}

} // namespace

// What the app accepts from the host of Melometa's lists, and as that host.
class ListsIndexTest : public QObject {
    Q_OBJECT

private slots:
    void readsEveryFile()
    {
        QJsonObject index = indexOfFiles();
        index.insert(kDaily, file(QStringLiteral("daily-0123456789ab.json"), 100, kHash.toUpper()));
        const Result<ListsIndex> read = parsed(index);
        QVERIFY(read);
        QCOMPARE(read.value().daily.path, QStringLiteral("daily-0123456789ab.json"));
        QCOMPARE(read.value().daily.sha256, kHash.toLatin1());
        QCOMPARE(read.value().songs.bytes, 100);
        QCOMPARE(read.value().countries.value(QStringLiteral("in")).path,
                 QStringLiteral("countries/in-0123456789ab.json"));

        index.insert(kCountries, QJsonObject());
        QVERIFY(parsed(index));
    }

    void refusesAnythingElse_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QJsonValue>("value");
        const QString good = QStringLiteral("daily-0123456789ab.json");
        const auto daily = [](const char* name, const QJsonValue& value) { QTest::newRow(name) << kDaily << value; };
        const auto dailyPath = [&daily](const char* name, const QString& path) { daily(name, file(path)); };

        QTest::newRow("another format") << QStringLiteral("format") << QJsonValue(2);
        QTest::newRow("format as text") << QStringLiteral("format") << QJsonValue(QStringLiteral("1"));
        daily("no daily lists", QJsonValue());
        daily("a list of files", QJsonArray{file(good)});
        dailyPath("no path", {});
        dailyPath("the folder above", QStringLiteral("../daily-0123456789ab.json"));
        dailyPath("another host", QStringLiteral("https://example.com/daily-0123456789ab.json"));
        dailyPath("another host without a scheme", QStringLiteral("//example.com/daily-0123456789ab.json"));
        dailyPath("the root", QStringLiteral("/daily-0123456789ab.json"));
        dailyPath("a backslash", QStringLiteral("x\\daily-0123456789ab.json"));
        dailyPath("a query", good + QStringLiteral("?x=1"));
        dailyPath("a line after it", good + QLatin1Char('\n'));
        dailyPath("a short id", QStringLiteral("daily-0123456789a.json"));
        dailyPath("another file's name", QStringLiteral("songs-0123456789ab.bin"));
        daily("a short checksum", file(good, 100, kHash.left(63)));
        daily("a long checksum", file(good, 100, kHash + QLatin1Char('a')));
        daily("no hex digits", file(good, 100, QString(64, QLatin1Char('g'))));
        daily("no size", file(good, 0));
        daily("a negative size", file(good, -5));
        daily("too large", file(good, lmp::core::melometa::DailyListsStore::MaxFileBytes + 1));
        QJsonObject fraction = file(good);
        fraction.insert(QStringLiteral("bytes"), 10.5);
        daily("part of a byte", fraction);
        QTest::newRow("no song list") << kSongs << QJsonValue();
        QTest::newRow("too large a song list")
            << kSongs
            << QJsonValue(file(QStringLiteral("songs-0123456789ab.bin"), lmp::core::melometa::SongList::MaxPackedBytes + 1));
        QTest::newRow("no countries") << kCountries << QJsonValue();
        const auto country = [](const char* name, const QString& code, const QString& path) {
            QTest::newRow(name) << kCountries << QJsonValue(QJsonObject{{code, file(path)}});
        };
        country("no country's code", QStringLiteral("../x"), QStringLiteral("countries/../x-0123456789ab.json"));
        country("a code in capitals", QStringLiteral("IN"), QStringLiteral("countries/IN-0123456789ab.json"));
        country("another country's file", QStringLiteral("in"), QStringLiteral("countries/br-0123456789ab.json"));
        country("a country outside its folder", QStringLiteral("in"), QStringLiteral("in-0123456789ab.json"));
    }

    void refusesAnythingElse()
    {
        QFETCH(QString, key);
        QFETCH(QJsonValue, value);
        QJsonObject index = indexOfFiles();
        index.insert(key, value);
        const Result<ListsIndex> read = parsed(index);
        QVERIFY(!read);
        QVERIFY(read.failure().kind == FailureKind::InvalidResponse);
    }

    void refusesWhatIsNoIndex()
    {
        for (const QByteArray& payload : {QByteArray(), QByteArray("<html>"), QByteArray("[]"), QByteArray("{")}) {
            QVERIFY(!parseListsIndex(payload));
        }
    }

    void onlySafeAddressesAreAsked()
    {
        const auto published = [](const char* text) {
            return listsFolderUrl(QString::fromLatin1(text), ListsHost::Published).toString();
        };
        QCOMPARE(published("https://lists.example"), QStringLiteral("https://lists.example/"));
        QCOMPARE(published("https://lists.example/a"), QStringLiteral("https://lists.example/a/"));
        for (const char* refused : {"", "lists.example", "http://lists.example", "http://localhost:8000",
                                    "https://me:secret@lists.example", "https://lists.example/?a=1", "file:///C:/lists"}) {
            QCOMPARE(published(refused), QString());
        }

        const auto developer = [](const char* text) {
            return listsFolderUrl(QString::fromLatin1(text), ListsHost::Developer).toString();
        };
        QCOMPARE(developer("http://localhost:8000"), QStringLiteral("http://localhost:8000/"));
        QCOMPARE(developer("http://127.0.0.1:8000/a/"), QStringLiteral("http://127.0.0.1:8000/a/"));
        QCOMPARE(developer("http://192.168.0.2"), QString());
        QCOMPARE(developer("http://lists.example"), QString());
    }

    void thePublishedAddressCanBeAsked()
    {
        qunsetenv(ListsAddressVariable);
        QVERIFY(!listsAddress().isEmpty());
    }
};

QTEST_GUILESS_MAIN(ListsIndexTest)
#include "tst_lists_index.moc"
