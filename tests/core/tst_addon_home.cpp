#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <functional>
#include <memory>

#include "FakePlaybackClock.h"
#include "ModeServiceFixture.h"
#include "core/addon/AddonHomeAnswer.h"
#include "core/addon/AddonHomeRows.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/addon/AddonTrackSourceResolver.h"
#include "core/db/AccountSchema.h"
#include "core/db/TrackRepository.h"
#include "core/model/CatalogSourceKey.h"
#include "core/net/HttpClient.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::Track;
using lmp::core::TrackSource;
using lmp::core::addon::AddonHomeRow;
using lmp::core::addon::AddonHomeRows;
using lmp::core::addon::AddonRow;
using lmp::core::addon::AddOutcome;
using lmp::core::addon::parseHomeRows;
using lmp::core::mode::SourceMode;
using lmp::test::FakeHttpTransport;
using lmp::test::ModeServiceFixture;

namespace {

const QString kManifest = QStringLiteral("/manifest");
const QString kMatch = QStringLiteral("/v1/match");
const QString kHome = QStringLiteral("/v1/home");
const QString kFirst = QStringLiteral("http://127.0.0.1:4680");
const QString kSecond = QStringLiteral("https://second.example.test");
const lmp::core::addon::AddonHost kHost{QStringLiteral("addon-1"), kFirst};

const QByteArray kPlain = R"("match","stream")";
const QByteArray kWithHome = R"("match","stream","home")";

QByteArray manifest(const QByteArray& name, const QByteArray& capabilities)
{
    return R"({"name":")" + name + R"(","contract":1,"capabilities":[)" + capabilities + "]}";
}

QByteArray songJson(const QByteArray& id, const QByteArray& more = {})
{
    return R"({"id":")" + id + R"(","title":"Blue Sky","artists":["Example Artist"])" + more + "}";
}

QByteArray rowJson(const QByteArray& id, const QByteArray& title, const QByteArray& songs)
{
    return R"({"id":")" + id + R"(","title":")" + title + R"(","songs":[)" + songs + "]}";
}

QByteArray rowsJson(const QByteArray& rows)
{
    return R"({"rows":[)" + rows + "]}";
}

QByteArray numbered(int count, const std::function<QByteArray(const QByteArray&)>& entry)
{
    QByteArrayList entries;
    for (int number = 1; number <= count; ++number) {
        entries.append(entry(QByteArray::number(number)));
    }
    return entries.join(',');
}

QStringList titlesOf(const QList<AddonHomeRow>& rows)
{
    QStringList titles;
    for (const AddonHomeRow& row : rows) {
        titles.append(row.title);
    }
    return titles;
}

// Answers each request of a real HTTP client, one per connection.
class LocalAddon : public QObject {
public:
    LocalAddon()
    {
        connect(&m_server, &QTcpServer::newConnection, this, [this]() {
            while (QTcpSocket* socket = m_server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]() { answer(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    [[nodiscard]] bool listen() { return m_server.listen(QHostAddress::LocalHost, 0); }
    [[nodiscard]] QString address() const { return QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort()); }

    // "GET /path" and the key it came with.
    QStringList requests;
    QHash<QByteArray, QByteArray> answers;

private:
    void answer(QTcpSocket* socket)
    {
        QByteArray& received = m_received[socket];
        received += socket->readAll();
        const qsizetype headEnd = received.indexOf("\r\n\r\n");
        if (headEnd < 0) {
            return;
        }
        const QByteArray head = received.left(headEnd);
        const QByteArray path = head.split(' ').value(1);
        const bool keyed = head.toLower().contains("authorization: bearer key-a");
        requests.append(QString::fromLatin1(head.split(' ').value(0) + ' ' + path + (keyed ? " keyed" : "")));
        m_received.remove(socket);
        const bool known = answers.contains(path) && (keyed || path == "/manifest");
        const QByteArray body = answers.value(path);
        // An empty search is a bad request, once the key was accepted.
        const QByteArray status = path == "/v1/match" ? "400 Bad Request" : known ? "200 OK" : "404 Not Found";
        socket->write("HTTP/1.1 " + status + "\r\nContent-Length: " + QByteArray::number(body.size())
                      + "\r\nConnection: close\r\n\r\n" + body);
        socket->disconnectFromHost();
    }

    QTcpServer m_server;
    QHash<QTcpSocket*, QByteArray> m_received;
};

} // namespace

// The rows playback addons offer for Home, and playing their songs.
class AddonHomeTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void readsRowsWithinTheirLimits();
    void leavesOutWhatIsBroken();
    void coversAreTheAddonsOwnOrSecure_data();
    void coversAreTheAddonsOwnOrSecure();
    void aSongsIdentityHoldsNoAddressAndLasts();
    void showsRowsInTheAddonsOrder();
    void anAddonGetsAFewRowsOfItsOwn();
    void twinTitlesNameTheirAddon();
    void aDeadAddonHasNoRows();
    void aFailedRefreshKeepsTheRows();
    void anAddonThatFailedIsAskedAgain();
    void onlyFailedAddonsAreAskedSooner();
    void asksAgainAfterAWhile();
    void rowsLeaveWithTheirAddon();
    void anotherSourceAsksAndShowsNothing();
    void playsARowsSongWithoutASearch();
    void aRowsSongIsSearchedForWhenItsAddonFails();
    void worksOverRealHttp();

private:
    [[nodiscard]] AddOutcome add(const QString& address, const QByteArray& name = "First",
                                 const QByteArray& capabilities = kWithHome);
    [[nodiscard]] QString addonId(qsizetype index) const { return m_modes->addons.addons().at(index).id; }
    [[nodiscard]] FakeHttpTransport& transport() { return m_modes->session.transport; }
    [[nodiscard]] bool answerHome(const QByteArray& body)
    {
        const bool answered = transport().answer(kHome, FakeHttpTransport::ok(body));
        QCoreApplication::processEvents();
        return answered;
    }
    [[nodiscard]] Result<TrackSource> resolve(const Track& track)
    {
        return ModeServiceFixture::outcomeOf(m_resolver->resolve(track))
            .value_or(lmp::core::Failure::of(FailureKind::Unknown, QStringLiteral("never finished")));
    }
    [[nodiscard]] Track rowSong() const { return m_rows->rows().first().shelf.items.first().track.value(); }

    std::unique_ptr<ModeServiceFixture> m_modes;
    FakePlaybackClock m_clock;
    std::unique_ptr<AddonHomeRows> m_rows;
    std::unique_ptr<lmp::core::db::TrackRepository> m_tracks;
    std::unique_ptr<lmp::core::addon::AddonTrackSourceResolver> m_resolver;
};

void AddonHomeTest::init()
{
    m_resolver.reset();
    m_tracks.reset();
    m_rows.reset();
    m_modes = std::make_unique<ModeServiceFixture>();
    m_modes->modes.start();
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_rows = std::make_unique<AddonHomeRows>(
        AddonHomeRows::Dependencies{m_modes->addons, m_modes->addonClient, m_modes->modes, m_clock});
    m_tracks = std::make_unique<lmp::core::db::TrackRepository>(m_modes->library.database());
    m_resolver = std::make_unique<lmp::core::addon::AddonTrackSourceResolver>(
        lmp::core::addon::AddonTrackSourceResolver::Dependencies{
            m_modes->addons, m_modes->addonClient, m_modes->modes, *m_tracks});
}

AddOutcome AddonHomeTest::add(const QString& address, const QByteArray& name, const QByteArray& capabilities)
{
    transport().script(kManifest, FakeHttpTransport::ok(manifest(name, capabilities)));
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::InvalidResponse, 400));
    return ModeServiceFixture::outcomeOf(m_modes->addons.add(address, QStringLiteral("key a"))).value_or(AddOutcome::Busy);
}

void AddonHomeTest::readsRowsWithinTheirLimits()
{
    const QByteArray songs = numbered(60, [](const QByteArray& id) { return songJson(id); });
    const auto rows = parseHomeRows(
        rowsJson(numbered(25, [&songs](const QByteArray& id) { return rowJson(id, "Row " + id, songs); })), kHost);
    QVERIFY(rows.has_value());
    QCOMPARE(rows->size(), lmp::core::addon::MaxRows);
    QCOMPARE(rows->first().title, QStringLiteral("Row 1"));
    QCOMPARE(rows->first().songs.size(), lmp::core::addon::MaxPerRow);

    const auto one = parseHomeRows(
        rowsJson(rowJson("r", " Long " + QByteArray(500, 't'),
                         R"({"id":"a","title":" Blue  Sky ","artists":["One",""," Two "],"album":"Sky","durationMs":213000})")),
        kHost);
    const Track song = one->first().songs.first();
    QCOMPARE(one->first().title.size(), 80);
    QCOMPARE(song.title, QStringLiteral("Blue Sky"));
    QCOMPARE(song.artist, QStringLiteral("One, Two"));
    QCOMPARE(song.album, QStringLiteral("Sky"));
    QCOMPARE(song.durationSeconds, 213.0);
    QCOMPARE(song.durationText, QStringLiteral("3:33"));
    QVERIFY(song.isRemote());
}

void AddonHomeTest::leavesOutWhatIsBroken()
{
    QVERIFY(!parseHomeRows("<html></html>", kHost).has_value());
    QVERIFY(!parseHomeRows(R"({"rows":{}})", kHost).has_value());
    QVERIFY(parseHomeRows(R"({"rows":[]})", kHost)->isEmpty());

    const QByteArray good = songJson("a");
    const QByteArray songs = QByteArrayList{
        R"({"title":"No id","artists":["A"]})", R"({"id":"b","artists":["A"]})", R"({"id":"c","title":"No artist"})",
        R"({"id":"d","title":"Not a list","artists":"A"})", R"({"id":")" + QByteArray(201, 'x') + R"(","title":"T","artists":["A"]})",
        "7", good, good, songJson("neg", R"(,"durationMs":-5)"), songJson("long", R"(,"durationMs":1e15)"),
        songJson("text", R"(,"durationMs":"213000")")}.join(',');
    const auto rows = parseHomeRows(
        rowsJson(QByteArrayList{"null", rowJson("", "No id", good), rowJson("n", " ", good), rowJson("e", "Empty", ""),
                                rowJson("r", "Kept", songs), rowJson("r", "Twice", good)}.join(',')),
        kHost);
    QCOMPARE(rows->size(), 1);
    QCOMPARE(rows->first().title, QStringLiteral("Kept"));
    QCOMPARE(rows->first().songs.size(), 4);
    for (const Track& song : rows->first().songs) {
        QCOMPARE(song.durationSeconds, 0.0);
        QVERIFY(song.durationText.isEmpty());
    }
}

void AddonHomeTest::coversAreTheAddonsOwnOrSecure_data()
{
    QTest::addColumn<QByteArray>("cover");
    QTest::addColumn<bool>("kept");
    QTest::newRow("own host") << QByteArrayLiteral("http://127.0.0.1:4680/c.jpg?expires=1&signature=x") << true;
    QTest::newRow("secure elsewhere") << QByteArrayLiteral("https://covers.example.test/c.jpg") << true;
    QTest::newRow("other port") << QByteArrayLiteral("http://127.0.0.1:4681/c.jpg") << false;
    QTest::newRow("other host") << QByteArrayLiteral("http://192.168.1.9:4680/c.jpg") << false;
    QTest::newRow("file") << QByteArrayLiteral("file:///C:/Windows/c.jpg") << false;
    QTest::newRow("no scheme") << QByteArrayLiteral("/covers/c.jpg") << false;
    QTest::newRow("password") << QByteArrayLiteral("https://me:secret@example.test/c.jpg") << false;
    QTest::newRow("too long") << QByteArrayLiteral("https://example.test/") + QByteArray(2100, 'c') << false;
}

void AddonHomeTest::coversAreTheAddonsOwnOrSecure()
{
    QFETCH(const QByteArray, cover);
    QFETCH(const bool, kept);
    const auto rows =
        parseHomeRows(rowsJson(rowJson("r", "Row", songJson("a", R"(,"artworkUrl":")" + cover + R"(")"))), kHost);
    QCOMPARE(rows->first().songs.first().artworkUrl, kept ? QString::fromLatin1(cover) : QString());
}

void AddonHomeTest::aSongsIdentityHoldsNoAddressAndLasts()
{
    const QByteArray cover = "http://127.0.0.1:4680/c.jpg?expires=1&signature=x";
    const auto rows = parseHomeRows(
        rowsJson(rowJson("r", "Row", songJson("a/b?c=d&key=ü", R"(,"artworkUrl":")" + cover + R"(")"))), kHost);
    const Track song = rows->first().songs.first();
    const lmp::core::addon::AddonSongIdentity identity{QStringLiteral("addon-1"), QStringLiteral("a/b?c=d&key=ü")};
    QCOMPARE(lmp::core::addon::addonSongIdentity(song), std::optional(identity));
    const QString key = lmp::core::catalogSourceKey(song);
    QVERIFY(key.contains(QStringLiteral("addon-1")));
    QVERIFY(!key.contains(QStringLiteral("127.0.0.1")));

    // In the saved queue, and in the library's songs across a start.
    const Track queued = Track::fromSnapshotJson(song.toSnapshotJson());
    QCOMPARE(lmp::core::catalogSourceKey(queued), key);
    QCOMPARE(queued.artworkUrl, QString::fromLatin1(cover));
    QVERIFY(m_tracks->upsertRemoteTrack(song, key).isOk());
    QVERIFY(m_modes->library.connection().exec(lmp::core::db::account_schema::RemoveTransientRemoteUrlsSql).isOk());
    QCOMPARE(m_modes->library.text("SELECT SourceUrl FROM Tracks WHERE Provider='addon';"), song.sourceUrl);
    QCOMPARE(m_modes->library.text("SELECT ArtworkUrl FROM Tracks WHERE Provider='addon';"), QString::fromLatin1(cover));

    // Its link is enough, wherever it was kept.
    Track kept;
    kept.sourceUrl = song.sourceUrl;
    QCOMPARE(lmp::core::addon::addonSongIdentity(kept), std::optional(identity));
    kept.sourceUrl = QStringLiteral("https://elsewhere.example.test/x.addon.invalid/a");
    QVERIFY(!lmp::core::addon::isAddonSong(kept));
}

void AddonHomeTest::anAddonGetsAFewRowsOfItsOwn()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QByteArrayList rows;
    for (int number = 0; number < 3 * lmp::core::home::MaxOwnRows; ++number) {
        const QByteArray id = QByteArray::number(number);
        rows.append(rowJson("row-" + id, "Row " + id, songJson("song-" + id)));
    }
    QVERIFY(answerHome(rowsJson(rows.join(','))));
    QCOMPARE(m_rows->rows().size(), lmp::core::home::MaxOwnRows);
    QCOMPARE(m_rows->rows().first().title, QStringLiteral("Row 0"));
}

void AddonHomeTest::showsRowsInTheAddonsOrder()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QCOMPARE(add(kSecond, "Second"), AddOutcome::Added);
    // The first was asked again when the list changed; only its newest
    // answer counts.
    QCOMPARE(transport().waitingCount(kHome), 3);
    QVERIFY(answerHome(rowsJson(rowJson("old", "Too late", songJson("o")))));
    QVERIFY(m_rows->rows().isEmpty());
    QVERIFY(answerHome(rowsJson(rowJson("a", "From first", songJson("a")))));
    QCOMPARE(titlesOf(m_rows->rows()), QStringList{QStringLiteral("From first")});
    QVERIFY(answerHome(rowsJson(rowJson("b", "From second", songJson("b")))));
    QCOMPARE(titlesOf(m_rows->rows()), QStringList({QStringLiteral("From first"), QStringLiteral("From second")}));
    QCOMPARE(m_rows->rows().last().addonName, QStringLiteral("Second"));

    m_modes->addons.moveUp(addonId(1));
    QCOMPARE(titlesOf(m_rows->rows()), QStringList({QStringLiteral("From second"), QStringLiteral("From first")}));
    const QString key = m_rows->rows().first().key;
    QCOMPARE(m_rows->row(key)->title, QStringLiteral("From second"));
    QVERIFY(!m_rows->row(QStringLiteral("addon:none:b")).has_value());
}

void AddonHomeTest::twinTitlesNameTheirAddon()
{
    const QByteArray same = rowsJson(rowJson("new", "Recently added", songJson("a")));
    for (int answers = 0; answers < 3; ++answers) {
        transport().script(kHome, FakeHttpTransport::ok(same));
    }
    QCOMPARE(add(kFirst, "Attic"), AddOutcome::Added);
    QTRY_COMPARE(titlesOf(m_rows->rows()), QStringList{QStringLiteral("Recently added")});
    QCOMPARE(add(kSecond, "Cellar"), AddOutcome::Added);
    QTRY_COMPARE(titlesOf(m_rows->rows()),
                 QStringList({QStringLiteral("Recently added · Attic"), QStringLiteral("Recently added · Cellar")}));

    // The same name too: their addresses differ.
    for (int answers = 0; answers < 2; ++answers) {
        transport().script(kHome, FakeHttpTransport::ok(same));
    }
    QCOMPARE(add(kSecond, "Attic"), AddOutcome::Added);
    QTRY_COMPARE(titlesOf(m_rows->rows()), QStringList({QStringLiteral("Recently added · 127.0.0.1:4680"),
                                                        QStringLiteral("Recently added · second.example.test")}));
}

void AddonHomeTest::aDeadAddonHasNoRows()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(transport().answer(kHome, FakeHttpTransport::failed(FailureKind::Timeout)));
    QTRY_VERIFY(!m_rows->isWaiting({}));
    QVERIFY(m_rows->rows().isEmpty());
}

void AddonHomeTest::aFailedRefreshKeepsTheRows()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(answerHome(rowsJson(rowJson("a", "Row", songJson("a")))));
    QCOMPARE(m_rows->rows().size(), 1);

    m_clock.advance(static_cast<std::uint64_t>(AddonHomeRows::RefreshInterval.count()));
    m_rows->load();
    // Shown until the answer is there.
    QCOMPARE(m_rows->rows().size(), 1);
    QVERIFY(transport().answer(kHome, FakeHttpTransport::failed(FailureKind::Timeout)));
    QTRY_VERIFY(!m_rows->isWaiting({}));
    QCOMPARE(m_rows->rows().size(), 1);

    // An answer without them takes them away.
    m_clock.advance(static_cast<std::uint64_t>(AddonHomeRows::RefreshInterval.count()));
    m_rows->load();
    QVERIFY(answerHome(rowsJson({})));
    QTRY_VERIFY(m_rows->rows().isEmpty());
}

void AddonHomeTest::anAddonThatFailedIsAskedAgain()
{
    constexpr auto wait = static_cast<std::uint64_t>(AddonHomeRows::FirstRetryAfter.count());
    QSignalSpy recovered(m_rows.get(), &AddonHomeRows::recovered);
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(transport().answer(kHome, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_VERIFY(!m_rows->isWaiting({}));

    // Looking at Home meanwhile does not hurry it.
    m_rows->load();
    m_clock.advance(wait - 1);
    QCOMPARE(transport().requestCount(kHome), 1);
    m_clock.advance(1);
    QCOMPARE(transport().requestCount(kHome), 2);
    QVERIFY(transport().answer(kHome, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_VERIFY(!m_rows->isWaiting({}));

    // Twice as long the next time.
    m_clock.advance(2 * wait - 1);
    QCOMPARE(transport().requestCount(kHome), 2);
    m_clock.advance(1);
    QCOMPARE(transport().requestCount(kHome), 3);
    QCOMPARE(recovered.count(), 0);
    QVERIFY(answerHome(rowsJson(rowJson("a", "Row", songJson("a")))));
    QTRY_COMPARE(m_rows->rows().size(), 1);
    QCOMPARE(recovered.count(), 1);

    m_clock.advance(static_cast<std::uint64_t>(AddonHomeRows::RefreshInterval.count()));
    QCOMPARE(transport().requestCount(kHome), 3);
}

void AddonHomeTest::onlyFailedAddonsAreAskedSooner()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(transport().answer(kHome, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_VERIFY(!m_rows->isWaiting({}));

    m_modes->addons.setEnabled(addonId(0), false);
    m_clock.advance(static_cast<std::uint64_t>(AddonHomeRows::RefreshInterval.count()));
    QCOMPARE(transport().requestCount(kHome), 1);
}

void AddonHomeTest::asksAgainAfterAWhile()
{
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QCOMPARE(transport().requestCount(kHome), 1);
    const auto& request = transport().requests.last();
    QCOMPARE(request.header("Authorization"), QByteArrayLiteral("Bearer key a"));
    QCOMPARE(request.timeout, std::chrono::milliseconds(10'000));
    QCOMPARE(request.redirects, lmp::core::net::RedirectPolicy::Refuse);
    QVERIFY(answerHome(rowsJson(rowJson("a", "Row", songJson("a")))));

    m_rows->load();
    m_clock.advance(static_cast<std::uint64_t>(AddonHomeRows::RefreshInterval.count()) - 1);
    m_rows->load();
    QCOMPARE(transport().requestCount(kHome), 1);
    m_clock.advance(1);
    m_rows->load();
    QCOMPARE(transport().requestCount(kHome), 2);
}

void AddonHomeTest::rowsLeaveWithTheirAddon()
{
    const QByteArray body = rowsJson(rowJson("a", "Row", songJson("a")));
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(answerHome(body));
    QCOMPARE(m_rows->rows().size(), 1);

    m_modes->addons.setEnabled(addonId(0), false);
    QVERIFY(m_rows->rows().isEmpty());
    m_rows->load();
    QCOMPARE(transport().waitingCount(kHome), 0);

    // Switched on it is asked again; removed meanwhile, its answer is dropped.
    m_modes->addons.setEnabled(addonId(0), true);
    QCOMPARE(transport().waitingCount(kHome), 1);
    QVERIFY(m_modes->addons.removeAll());
    QVERIFY(answerHome(body));
    QVERIFY(m_rows->rows().isEmpty());
}

void AddonHomeTest::anotherSourceAsksAndShowsNothing()
{
    const QByteArray body = rowsJson(rowJson("a", "Row", songJson("a")));
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(answerHome(body));
    m_clock.advance(static_cast<std::uint64_t>(AddonHomeRows::RefreshInterval.count()));
    m_rows->load();
    QSignalSpy changed(m_rows.get(), &AddonHomeRows::changed);
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    QVERIFY(m_rows->rows().isEmpty());
    QCOMPARE(changed.count(), 1);
    QVERIFY(answerHome(body));
    QVERIFY(m_rows->rows().isEmpty());

    const qsizetype asked = transport().requests.size();
    m_rows->load();
    m_modes->addons.setEnabled(addonId(0), false);
    m_modes->addons.setEnabled(addonId(0), true);
    QCOMPARE(transport().requests.size(), asked);
}

void AddonHomeTest::playsARowsSongWithoutASearch()
{
    QCOMPARE(add(kSecond, "Second", kPlain), AddOutcome::Added);
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(answerHome(rowsJson(rowJson("r", "Row", songJson("a/1")))));
    transport().requests.clear();
    transport().script(QStringLiteral("/v1/stream/a/1"), FakeHttpTransport::ok({}));
    const Result<TrackSource> source = resolve(rowSong());
    QVERIFY(source.isOk());
    QCOMPARE(source.value().url.toString(QUrl::FullyEncoded),
             QStringLiteral("http://127.0.0.1:4680/v1/stream/a%2F1?access_token=key%20a"));
    QCOMPARE(transport().requestCount(kMatch), 0);
    // Kept, so its plays are counted; never with the address or the key.
    QCOMPARE(m_modes->library.number("SELECT COUNT(*) FROM Tracks WHERE Provider='addon';"), 1);
    QCOMPARE(m_modes->library.number("SELECT COUNT(*) FROM Tracks WHERE SourceUrl LIKE '%127.0.0.1%' OR FilePath<>'';"), 0);
}

void AddonHomeTest::aRowsSongIsSearchedForWhenItsAddonFails()
{
    const QByteArray offer = R"({"candidates":[{"id":"other","title":"Blue Sky","artist":"Example Artist"}]})";
    QCOMPARE(add(kSecond, "Second", kPlain), AddOutcome::Added);
    QCOMPARE(add(kFirst), AddOutcome::Added);
    QVERIFY(answerHome(rowsJson(rowJson("r", "Row", songJson("a")))));
    const Track song = rowSong();
    const QString own = QStringLiteral("/v1/stream/a");
    const QString other = QStringLiteral("/v1/stream/other");
    transport().requests.clear();

    // It does not answer: only the other addon is asked for the song.
    transport().script(own, FakeHttpTransport::failed(FailureKind::Timeout));
    transport().script(kMatch, FakeHttpTransport::ok(R"({"candidates":[]})"));
    QCOMPARE(resolve(song).failure().kind, FailureKind::Timeout);
    QCOMPARE(transport().requestCount(kMatch), 1);

    // The song is gone there: every addon is asked, this one too.
    transport().script(own, FakeHttpTransport::failed(FailureKind::NotFound, 404));
    transport().script(kMatch, FakeHttpTransport::ok(R"({"candidates":[]})"));
    transport().script(kMatch, FakeHttpTransport::ok(offer));
    transport().script(other, FakeHttpTransport::ok({}));
    const Result<TrackSource> found = resolve(song);
    QVERIFY(found.isOk());
    QCOMPARE(found.value().url.port(), 4680);

    // Switched off: the other addon plays it.
    m_modes->addons.setEnabled(addonId(1), false);
    transport().script(kMatch, FakeHttpTransport::ok(offer));
    transport().script(other, FakeHttpTransport::ok({}));
    const Result<TrackSource> elsewhere = resolve(song);
    QVERIFY(elsewhere.isOk());
    QCOMPARE(elsewhere.value().url.host(), QUrl(kSecond).host());

    QVERIFY(m_modes->addons.removeAll());
    QCOMPARE(resolve(song).failure().kind, FailureKind::NotAvailable);
}

void AddonHomeTest::worksOverRealHttp()
{
    LocalAddon server;
    QVERIFY(server.listen());
    const QByteArray cover = server.address().toLatin1() + "/covers/a.jpg";
    server.answers.insert("/manifest", manifest("Local", kWithHome));
    server.answers.insert("/v1/home", rowsJson(rowJson("r", "Row", songJson("a 1", R"(,"artworkUrl":")" + cover + R"(")"))));
    server.answers.insert("/v1/stream/a%201", "sound");

    lmp::core::net::HttpClient http;
    lmp::core::addon::AddonClient client(http);
    lmp::core::addon::AddonList addons(
        {m_modes->session.settings, m_modes->session.secrets, client, m_modes->session.gate});
    AddonHomeRows rows({addons, client, m_modes->modes, m_clock});
    lmp::core::addon::AddonTrackSourceResolver resolver({addons, client, m_modes->modes, *m_tracks});
    QCOMPARE(ModeServiceFixture::outcomeOf(addons.add(server.address(), QStringLiteral("key-a"))),
             std::optional(AddOutcome::Added));
    QTRY_COMPARE(rows.rows().size(), 1);
    const Track song = rows.rows().first().shelf.items.first().track.value();
    QCOMPARE(song.artworkUrl, QString::fromLatin1(cover));

    const std::optional<Result<TrackSource>> source = ModeServiceFixture::outcomeOf(resolver.resolve(song));
    QVERIFY(source && source->isOk());
    QCOMPARE(source->value().url.path(), QStringLiteral("/v1/stream/a 1"));
    QCOMPARE(server.requests,
             QStringList({QStringLiteral("GET /manifest"), QStringLiteral("POST /v1/match keyed"),
                          QStringLiteral("GET /v1/home keyed"), QStringLiteral("GET /v1/stream/a%201 keyed")}));
}

QTEST_GUILESS_MAIN(AddonHomeTest)
#include "tst_addon_home.moc"
