#include <QFuture>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QUrlQuery>

#include <memory>

#include "FakeHttpTransport.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/Songwriters.h"

using lmp::core::FailureKind;
using lmp::core::melometa::MelometaClient;
using lmp::core::melometa::Songwriters;
using lmp::test::FakeHttpTransport;

namespace {

const QString kSearch = QStringLiteral("/ws/2/recording");

[[nodiscard]] QString idOf(int number)
{
    return QStringLiteral("00000000-0000-4000-8000-%1").arg(number, 12, 10, QLatin1Char('0'));
}

[[nodiscard]] QString pathOf(int number)
{
    return kSearch + QLatin1Char('/') + idOf(number);
}

[[nodiscard]] QString recordingJson(int number, const QString& title, const QString& artist)
{
    return QStringLiteral(R"({"id":"%1","title":"%2","artist-credit":[{"name":"%3"}]})").arg(idOf(number), title, artist);
}

[[nodiscard]] FakeHttpTransport::Outcome recordings(const QStringList& entries)
{
    return FakeHttpTransport::ok(QStringLiteral(R"({"recordings":[%1]})").arg(entries.join(QLatin1Char(','))).toUtf8());
}

// Each credit is "role:Name".
[[nodiscard]] FakeHttpTransport::Outcome works(const QStringList& credits)
{
    QStringList people;
    for (const QString& credit : credits) {
        people.append(QStringLiteral(R"({"type":"%1","artist":{"name":"%2"}})")
                          .arg(credit.section(QLatin1Char(':'), 0, 0), credit.section(QLatin1Char(':'), 1)));
    }
    return FakeHttpTransport::ok(
        QStringLiteral(R"({"relations":[{"type":"performance","work":{"relations":[%1]}}]})")
            .arg(people.join(QLatin1Char(',')))
            .toUtf8());
}

} // namespace

class SongwritersTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void namesEachWriterOnce();
    void triesTheNextRecordingWhenOneHasNone();
    void givesUpAfterAFew();
    void otherSongsAreNotLookedAt();
    void songsWithoutANameAreNotAskedFor();
    void aBusyServiceIsAFailure();

private:
    [[nodiscard]] Songwriters::Outcome find(const QString& title, const QString& artist);

    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<MelometaClient> m_client;
    std::unique_ptr<Songwriters> m_writers;
};

void SongwritersTest::init()
{
    m_writers.reset();
    m_network = std::make_unique<FakeHttpTransport>();
    m_client = std::make_unique<MelometaClient>(MelometaClient::Transports{
        .musicBrainz = *m_network, .listenBrainz = *m_network, .wikimedia = *m_network, .lrclib = *m_network});
    m_writers = std::make_unique<Songwriters>(*m_client);
}

Songwriters::Outcome SongwritersTest::find(const QString& title, const QString& artist)
{
    QFuture<Songwriters::Outcome> answer = m_writers->find(title, artist);
    if (!QTest::qWaitFor([&answer]() { return answer.isFinished(); })) {
        return lmp::core::Failure::of(FailureKind::Timeout, QStringLiteral("no answer"));
    }
    return answer.result();
}

void SongwritersTest::namesEachWriterOnce()
{
    m_network->script(kSearch, recordings({recordingJson(1, "Sunrise", "Mira Sol")}));
    m_network->script(pathOf(1), works({"composer:Ana Lune", "lyricist:Tomas Reed", "writer:Ana Lune",
                                        "publisher:Big House", "composer:[traditional]"}));
    const auto found = find(QStringLiteral("Sunrise (Official Video)"), QStringLiteral("Mira Sol, Asha Rao"));
    QVERIFY(found);
    QCOMPARE(found.value(), QStringList({"Ana Lune", "Tomas Reed"}));

    const QUrlQuery sent(m_network->requests.constFirst().url);
    QCOMPARE(sent.queryItemValue(QStringLiteral("query"), QUrl::FullyDecoded),
             QStringLiteral(R"(recording:"Sunrise" AND artist:"Mira Sol")"));
}

void SongwritersTest::triesTheNextRecordingWhenOneHasNone()
{
    m_network->script(kSearch, recordings({recordingJson(1, "Sunrise", "Mira Sol"), recordingJson(2, "Sunrise", "Mira Sol")}));
    m_network->script(pathOf(1), FakeHttpTransport::ok(R"({"relations":[]})"));
    m_network->script(pathOf(2), works({"writer:Ana Lune"}));
    const auto found = find(QStringLiteral("Sunrise"), QStringLiteral("Mira Sol"));
    QVERIFY(found);
    QCOMPARE(found.value(), QStringList({"Ana Lune"}));
}

void SongwritersTest::givesUpAfterAFew()
{
    QStringList entries;
    for (int number = 1; number <= 5; ++number) {
        entries.append(recordingJson(number, "Sunrise", "Mira Sol"));
        m_network->script(pathOf(number), works({}));
    }
    m_network->script(kSearch, recordings(entries));
    const auto found = find(QStringLiteral("Sunrise"), QStringLiteral("Mira Sol"));
    QVERIFY(found);
    QVERIFY(found.value().isEmpty());
    QCOMPARE(m_network->requests.size(), 1 + Songwriters::MaxRecordings);
}

void SongwritersTest::otherSongsAreNotLookedAt()
{
    m_network->script(kSearch, recordings({recordingJson(1, "Sunrise", "Another Band"),
                                           recordingJson(2, "Sunrise (Night Remix)", "Mira Sol"),
                                           recordingJson(3, "Sunset", "Mira Sol")}));
    const auto found = find(QStringLiteral("Sunrise"), QStringLiteral("Mira Sol"));
    QVERIFY(found);
    QVERIFY(found.value().isEmpty());
    QCOMPARE(m_network->requests.size(), 1);
}

void SongwritersTest::songsWithoutANameAreNotAskedFor()
{
    QVERIFY(find(QString(), QStringLiteral("Mira Sol")).value().isEmpty());
    QVERIFY(find(QStringLiteral("Sunrise"), QString()).value().isEmpty());
    QVERIFY(m_network->requests.isEmpty());
}

void SongwritersTest::aBusyServiceIsAFailure()
{
    m_network->script(kSearch, FakeHttpTransport::failed(FailureKind::RateLimited, 503));
    QVERIFY(!find(QStringLiteral("Sunrise"), QStringLiteral("Mira Sol")));
}

QTEST_GUILESS_MAIN(SongwritersTest)
#include "tst_songwriters.moc"
