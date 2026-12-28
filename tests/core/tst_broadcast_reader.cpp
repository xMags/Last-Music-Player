#include <QHash>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrl>

#include <optional>

#include "core/app/AppIdentity.h"
#include "core/broadcast/BroadcastReader.h"

using lmp::core::broadcast::BroadcastEnding;
using lmp::core::broadcast::BroadcastReader;
namespace net = lmp::core::net;

namespace {

// Serves files by path. A path with several answers gives them one after the
// other, and the last one from then on.
class WebServer : public QTcpServer {
public:
    WebServer()
    {
        connect(this, &QTcpServer::newConnection, this, [this]() {
            QTcpSocket* visitor = nextPendingConnection();
            connect(visitor, &QTcpSocket::readyRead, visitor, [this, visitor]() {
                const QByteArray request = visitor->readAll();
                if (request.contains("\r\n\r\n")) {
                    lastRequest = request;
                    visitor->write(answerTo(QString::fromLatin1(request.split(' ').value(1))));
                    visitor->disconnectFromHost();
                }
            });
        });
        isListening = listen(QHostAddress::LocalHost);
    }

    void serve(const QString& path, const QByteArrayList& contents)
    {
        for (const QByteArray& content : contents) {
            m_answers[path].append("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: "
                                   + QByteArray::number(content.size()) + "\r\n\r\n" + content);
        }
    }
    // As a station that names its song after every so many bytes of sound.
    void serveNamed(const QString& path, int soundBytes, const QByteArray& content)
    {
        m_answers[path] = {"HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: audio/mpeg\r\nicy-metaint: "
                           + QByteArray::number(soundBytes) + "\r\n\r\n" + content};
    }
    void redirect(const QString& path, const QByteArray& address)
    {
        m_answers[path] = {"HTTP/1.1 302 Found\r\nConnection: close\r\nContent-Length: 0\r\nLocation: " + address
                           + "\r\n\r\n"};
    }
    [[nodiscard]] QUrl address(const QString& path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(serverPort()).arg(path));
    }

    QStringList asked;
    QByteArray lastRequest;
    bool isListening = false;

private:
    [[nodiscard]] QByteArray answerTo(const QString& path)
    {
        asked.append(path);
        QByteArrayList& answers = m_answers[path];
        if (answers.isEmpty()) {
            return "HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
        }
        return answers.size() > 1 ? answers.takeFirst() : answers.constFirst();
    }

    QHash<QString, QByteArrayList> m_answers;
};

// Takes everything a station sends.
class Listener {
public:
    explicit Listener(const QUrl& address, net::AddressCheck mayOpen = &net::isWebAddress)
        : m_reader(address, std::move(mayOpen))
    {
        QObject::connect(&m_reader, &BroadcastReader::arrived, &m_reader, [this]() { sound += m_reader.take(); });
        QObject::connect(&m_reader, &BroadcastReader::finished, &m_reader, [this](BroadcastEnding how, const QString&) {
            sound += m_reader.take();
            ending = how;
        });
    }

    [[nodiscard]] QString songTitle() const { return m_reader.songTitle(); }

    QByteArray sound;
    std::optional<BroadcastEnding> ending;

private:
    BroadcastReader m_reader;
};

[[nodiscard]] QByteArray frame(const QByteArray& name)
{
    return "\xFF\xF1" + name;
}

[[nodiscard]] QByteArray listOf(int first, const QByteArrayList& names)
{
    QByteArray list = "#EXTM3U\n#EXT-X-TARGETDURATION:1\n#EXT-X-MEDIA-SEQUENCE:" + QByteArray::number(first) + '\n';
    for (const QByteArray& name : names) {
        list += "#EXTINF:10.0,\n" + name + '\n';
    }
    return list;
}

const QString kList = QStringLiteral("/live/list.m3u8");

} // namespace

class BroadcastReaderTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void readsOneLongFile();
    void saysWhoIsListening();
    void readsTheSongOutOfTheSound();
    void joinsThePieces();
    void tellsWhenItCannotJoin();
    void tellsWhenPiecesAreGone();
    void opensOnlyCheckedAddresses();
    void neverOpensAnAddressAtHome();

private:
    std::unique_ptr<WebServer> m_server;
};

void BroadcastReaderTest::init()
{
    m_server = std::make_unique<WebServer>();
    QVERIFY(m_server->isListening);
}

void BroadcastReaderTest::readsOneLongFile()
{
    m_server->serve(QStringLiteral("/live"), {"sound"});
    m_server->redirect(QStringLiteral("/"), "/live");
    const Listener listener(m_server->address(QStringLiteral("/")));
    QTRY_COMPARE(listener.ending, BroadcastEnding::Ended);
    QCOMPARE(listener.sound, QByteArray("sound"));

    const Listener lost(m_server->address(QStringLiteral("/missing")));
    QTRY_COMPARE(lost.ending, BroadcastEnding::Failed);
    QCOMPARE(lost.sound, QByteArray());
}

void BroadcastReaderTest::saysWhoIsListening()
{
    m_server->serve(QStringLiteral("/live"), {"sound"});
    const Listener listener(m_server->address(QStringLiteral("/live")));
    QTRY_COMPARE(listener.ending, BroadcastEnding::Ended);
    QVERIFY(m_server->lastRequest.contains("\r\nUser-Agent: " + lmp::core::AppIdentity::publicUserAgent() + "\r\n"));
}

void BroadcastReaderTest::readsTheSongOutOfTheSound()
{
    const QByteArray title = QByteArray("StreamTitle='Asha - One';").leftJustified(32, '\0');
    m_server->serveNamed(QStringLiteral("/live"), 5, "sound" + QByteArray(1, '\2') + title + "goes " + '\0' + "on");
    const Listener listener(m_server->address(QStringLiteral("/live")));
    QTRY_COMPARE(listener.ending, BroadcastEnding::Ended);
    QVERIFY(m_server->lastRequest.toLower().contains("\r\nicy-metadata: 1\r\n"));
    QCOMPARE(listener.sound, QByteArray("soundgoes on"));
    QCOMPARE(listener.songTitle(), QStringLiteral("Asha - One"));
}

void BroadcastReaderTest::joinsThePieces()
{
    m_server->serve(QStringLiteral("/top.m3u8"), {"#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=64000\nlow.m3u8\n"
                                                  "#EXT-X-STREAM-INF:BANDWIDTH=128000\nlive/list.m3u8\n"});
    // Then an old copy, and a list whose fourth piece is lost.
    m_server->serve(kList, {listOf(1, {"1", "2", "3"}), listOf(1, {"1", "2"}),
                            listOf(2, {"2", "3", "4", "5"}) + "#EXT-X-ENDLIST\n"});
    m_server->serve(QStringLiteral("/live/2"), {frame("two")});
    m_server->serve(QStringLiteral("/live/3"), {frame("three")});
    m_server->serve(QStringLiteral("/live/5"), {frame("five")});

    const Listener listener(m_server->address(QStringLiteral("/top.m3u8")));
    QTRY_COMPARE_WITH_TIMEOUT(listener.ending, BroadcastEnding::Ended, 10'000);
    QCOMPARE(listener.sound, frame("two") + frame("three") + frame("five"));
}

void BroadcastReaderTest::tellsWhenItCannotJoin()
{
    m_server->serve(kList, {"#EXTM3U\n#EXT-X-MAP:URI=\"init.mp4\"\na.m4s\n"});
    const Listener listener(m_server->address(kList));
    QTRY_COMPARE(listener.ending, BroadcastEnding::NotUnderstood);
}

void BroadcastReaderTest::tellsWhenPiecesAreGone()
{
    m_server->serve(kList, {listOf(1, {"a", "b", "c", "d"}) + "#EXT-X-ENDLIST\n"});
    const Listener listener(m_server->address(kList));
    QTRY_COMPARE(listener.ending, BroadcastEnding::Failed);
    QCOMPARE(m_server->asked.last(), QStringLiteral("/live/c"));
}

void BroadcastReaderTest::opensOnlyCheckedAddresses()
{
    const auto isNotSecret = [](const QUrl& address) {
        return QtFuture::makeReadyValueFuture(!address.path().contains(QStringLiteral("secret")));
    };
    m_server->serve(QStringLiteral("/secret"), {frame("secret")});
    m_server->redirect(QStringLiteral("/moved"), "/secret");
    m_server->serve(kList, {listOf(1, {"/secret", "/moved", "/secret"}) + "#EXT-X-ENDLIST\n"});

    for (const QString& path : {QStringLiteral("/secret"), QStringLiteral("/moved"), kList}) {
        const Listener listener(m_server->address(path), isNotSecret);
        QTRY_COMPARE(listener.ending, BroadcastEnding::Failed);
        QCOMPARE(listener.sound, QByteArray());
    }
    QVERIFY(!m_server->asked.contains(QStringLiteral("/secret")));
}

void BroadcastReaderTest::neverOpensAnAddressAtHome()
{
    m_server->serve(QStringLiteral("/live"), {"sound"});
    QUrl byName = m_server->address(QStringLiteral("/live"));
    byName.setHost(QStringLiteral("localhost"));
    for (const QUrl& address : {m_server->address(QStringLiteral("/live")), byName}) {
        const Listener listener(address, &net::leadsToInternet);
        QTRY_COMPARE(listener.ending, BroadcastEnding::Failed);
    }
    QVERIFY(m_server->asked.isEmpty());
}

QTEST_GUILESS_MAIN(BroadcastReaderTest)
#include "tst_broadcast_reader.moc"
