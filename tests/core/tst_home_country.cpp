#include <QObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "FakeHttpTransport.h"
#include "core/melometa/HomeCountry.h"
#include "core/settings/SettingsStore.h"

using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::SettingsStore;
using lmp::core::melometa::countryInLocationAnswer;
using lmp::core::melometa::HomeCountry;
using lmp::core::melometa::locationAddress;
using lmp::core::net::HttpResponse;
using lmp::test::FakeHttpTransport;

namespace {

const QString kLocationPath = QStringLiteral("/cdn-cgi/trace");

[[nodiscard]] HttpResponse located(const QByteArray& country)
{
    return {.status = 200, .headers = {}, .body = "h=example\nip=192.0.2.1\nloc=" + country + "\ntls=TLSv1.3\n"};
}

} // namespace

// Whose music Home shows: the connection's country until one is picked.
class HomeCountryTest : public QObject {
    Q_OBJECT

private slots:
    void readsOnlyARealCountry()
    {
        QCOMPARE(countryInLocationAnswer("colo=BOM\nloc=IN\nwarp=off\n"), QStringLiteral("in"));
        for (const QByteArray& answer : {QByteArray(), QByteArray("<html>loc=IN"), QByteArray("loc=XX\n"),
                                         QByteArray("loc=T1\n"), QByteArray("loc=../in\n")}) {
            QCOMPARE(countryInLocationAnswer(answer), QString());
        }
    }

    void theConnectionsCountryIsFoundOnceAndKept()
    {
        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        FakeHttpTransport network;
        HomeCountry country(settings, network);
        QSignalSpy changed(&country, &HomeCountry::changed);
        QCOMPARE(country.wanted(), QString());

        // Nobody answers: the world, and the next visit asks again.
        country.locate();
        QVERIFY(network.answer(kLocationPath, Failure::of(FailureKind::Network, QStringLiteral("no network"))));
        QCOMPARE(country.wanted(), QString());
        QCOMPARE(changed.count(), 0);

        country.locate();
        QVERIFY(network.answer(kLocationPath, located("IN")));
        QCOMPARE(country.wanted(), QStringLiteral("in"));
        QCOMPARE(changed.count(), 1);
        country.locate();
        QCOMPARE(network.requests.size(), 2);

        // Known at the next start, before anyone answered.
        QCOMPARE(HomeCountry(settings, network).wanted(), QStringLiteral("in"));
    }

    void theHostOfTheListsIsAskedOnceThereIsOne()
    {
        QCOMPARE(locationAddress({}), QUrl(QStringLiteral("https://www.cloudflare.com/cdn-cgi/trace")));

        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        FakeHttpTransport network;
        HomeCountry country(settings, network, QUrl(QStringLiteral("https://lists.example/lists/")));
        country.locate();
        QCOMPARE(network.requests.constFirst().url, QUrl(QStringLiteral("https://lists.example/cdn-cgi/trace")));
    }

    void nobodyIsAskedBeforeItMay()
    {
        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        FakeHttpTransport network;
        bool mayAsk = false;
        HomeCountry country(settings, network, {}, [&mayAsk]() { return mayAsk; });
        country.locate();
        QVERIFY(network.requests.isEmpty());

        mayAsk = true;
        country.locate();
        QCOMPARE(network.requests.size(), 1);
    }

    void aPickedCountryAsksNobody()
    {
        const QTemporaryDir folder;
        SettingsStore settings(folder.filePath(QStringLiteral("Settings.json")));
        FakeHttpTransport network;
        HomeCountry country(settings, network);
        country.choose(QStringLiteral("br"));
        country.locate();
        QCOMPARE(country.wanted(), QStringLiteral("br"));

        country.choose(HomeCountry::Worldwide);
        country.locate();
        QCOMPARE(country.wanted(), QString());
        QVERIFY(network.requests.isEmpty());

        // Picked while the answer was on its way: the pick stays.
        country.choose(HomeCountry::Automatic);
        country.locate();
        country.choose(QStringLiteral("br"));
        QVERIFY(network.answer(kLocationPath, located("IN")));
        QCOMPARE(country.wanted(), QStringLiteral("br"));
        country.choose(HomeCountry::Automatic);
        QCOMPARE(country.wanted(), QStringLiteral("in"));
    }
};

QTEST_GUILESS_MAIN(HomeCountryTest)
#include "tst_home_country.moc"
