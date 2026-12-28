#include <QHostAddress>
#include <QTest>
#include <QUrl>

#include "core/broadcast/PiecePlaylist.h"
#include "core/broadcast/PieceSound.h"
#include "core/net/PublicAddress.h"

namespace broadcast = lmp::core::broadcast;
using broadcast::PiecePlaylist;
using broadcast::PlaylistPiece;

namespace {

const QUrl kBase(QStringLiteral("https://example.com/radio/list.m3u8"));

constexpr int TableId = 0x100;
constexpr int VideoId = 0x101;
constexpr int SoundId = 0x102;

[[nodiscard]] QByteArray listOf(int first, const QByteArrayList& names)
{
    QByteArray list = "#EXTM3U\n#EXT-X-TARGETDURATION:8\n#EXT-X-MEDIA-SEQUENCE:" + QByteArray::number(first) + '\n';
    for (const QByteArray& name : names) {
        list += "#EXTINF:8.0,\n" + name + '\n';
    }
    return list;
}

[[nodiscard]] PiecePlaylist numbered(std::initializer_list<int> numbers)
{
    PiecePlaylist playlist;
    for (const int number : numbers) {
        playlist.pieces.append({kBase, number, 8.0});
    }
    return playlist;
}

[[nodiscard]] QList<int> numbersOf(const QList<PlaylistPiece>& pieces)
{
    QList<int> numbers;
    for (const PlaylistPiece& piece : pieces) {
        numbers.append(static_cast<int>(piece.number));
    }
    return numbers;
}

// Fills what is left with an extra field, as senders do.
[[nodiscard]] QByteArray packet(int id, bool isFirst, const QByteArray& payload)
{
    constexpr qsizetype PacketBytes = 188;
    constexpr qsizetype HeadBytes = 4;
    QByteArray head;
    head.append('\x47').append(static_cast<char>((isFirst ? 0x40 : 0) | id >> 8)).append(static_cast<char>(id & 0xFF));
    const qsizetype spare = PacketBytes - HeadBytes - payload.size();
    if (spare > 0) {
        head.append('\x30').append(static_cast<char>(spare - 1)).append(QByteArray(spare - 1, '\xFF'));
    } else {
        head.append('\x10');
    }
    return head + payload;
}

[[nodiscard]] QByteArray table(const QByteArray& hex)
{
    constexpr qsizetype ChecksumBytes = 4;
    const QByteArray body = QByteArray::fromHex(hex);
    const char length = static_cast<char>(body.size() + ChecksumBytes);
    return QByteArray::fromHex("0000b0") + length + body + QByteArray(ChecksumBytes, '\0');
}

[[nodiscard]] QByteArray timed(const QByteArray& sound)
{
    return QByteArray::fromHex("000001c000008080050102030405") + sound;
}

} // namespace

class BroadcastPiecesTest : public QObject {
    Q_OBJECT

private slots:
    void tellsPlaylists();
    void choosesTheBestSound();
    void namesThePieces();
    void refusesWhatCannotBeJoined_data();
    void refusesWhatCannotBeJoined();
    void startsALittleBehind();
    void followsAStation();
    void takesSoundOutOfPackets();
    void takesSoundWithoutTags();
    void findsNoSoundInOtherData();
    void tellsPublicAddresses_data();
    void tellsPublicAddresses();
};

void BroadcastPiecesTest::tellsPlaylists()
{
    const QUrl plain(QStringLiteral("https://example.com/live"));
    QVERIFY(broadcast::isPiecePlaylist("audio/x-mpegURL", plain));
    QVERIFY(broadcast::isPiecePlaylist("text/plain", QUrl(QStringLiteral("https://example.com/a.M3U8?x=1"))));
    QVERIFY(!broadcast::isPiecePlaylist("audio/mpeg", plain));
}

void BroadcastPiecesTest::choosesTheBestSound()
{
    const QByteArray list = "#EXTM3U\r\n#EXT-X-STREAM-INF:BANDWIDTH=900000,RESOLUTION=640x360\r\nvideo.m3u8\r\n"
                            "#EXT-X-STREAM-INF:CODECS=\"mp4a.40.5,BANDWIDTH=9\",BANDWIDTH=64000\r\nlow.m3u8\r\n"
                            "#EXT-X-STREAM-INF:BANDWIDTH=128000\r\n../high.m3u8\r\n";
    QCOMPARE(broadcast::bestVersionIn(list, kBase), QUrl(QStringLiteral("https://example.com/high.m3u8")));

    const QByteArray pictures = "#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=900000,RESOLUTION=1x1\nbig.m3u8\n"
                                "#EXT-X-STREAM-INF:BANDWIDTH=300000,RESOLUTION=1x1\nsmall.m3u8\n";
    QCOMPARE(broadcast::bestVersionIn(pictures, kBase), QUrl(QStringLiteral("https://example.com/radio/small.m3u8")));
    QVERIFY(!broadcast::bestVersionIn(listOf(1, {"a.aac"}), kBase));
}

void BroadcastPiecesTest::namesThePieces()
{
    const auto playlist = broadcast::parsePiecePlaylist(listOf(7, {"file:///secret", "../b.aac?x=1"}), kBase);
    QVERIFY(playlist);
    QCOMPARE(playlist->pieceSeconds, 8.0);
    QVERIFY(!playlist->hasEnded);
    // Only web addresses count, and the numbers go on.
    QCOMPARE(playlist->pieces.size(), 1);
    QCOMPARE(playlist->pieces.first().address, QUrl(QStringLiteral("https://example.com/b.aac?x=1")));
    QCOMPARE(playlist->pieces.first().number, 8);
}

void BroadcastPiecesTest::refusesWhatCannotBeJoined_data()
{
    QTest::addColumn<QByteArray>("list");
    QTest::newRow("no playlist") << QByteArray("<html></html>");
    QTest::newRow("locked") << QByteArray("#EXTM3U\n#EXT-X-KEY:METHOD=AES-128,URI=\"k\"\na.ts\n");
    QTest::newRow("parts of an MP4 file") << QByteArray("#EXTM3U\n#EXT-X-MAP:URI=\"init.mp4\"\na.m4s\n");
}

void BroadcastPiecesTest::refusesWhatCannotBeJoined()
{
    QFETCH(const QByteArray, list);
    QVERIFY(!broadcast::parsePiecePlaylist(list, kBase));
}

void BroadcastPiecesTest::startsALittleBehind()
{
    QCOMPARE(numbersOf(broadcast::piecesToStartWith(numbered({1, 2, 3, 4}))), QList<int>({3, 4}));

    PiecePlaylist recording = numbered({1, 2, 3, 4});
    recording.hasEnded = true;
    QCOMPARE(numbersOf(broadcast::piecesToStartWith(recording)), QList<int>({1, 2, 3, 4}));

    PiecePlaylist longPieces = numbered({1, 2, 3});
    for (PlaylistPiece& piece : longPieces.pieces) {
        piece.seconds = 30.0;
    }
    QCOMPARE(numbersOf(broadcast::piecesToStartWith(longPieces)), QList<int>({2, 3}));
}

void BroadcastPiecesTest::followsAStation()
{
    QCOMPARE(numbersOf(broadcast::piecesFrom(numbered({4, 5, 6}), 6)), QList<int>({6}));
    QCOMPARE(numbersOf(broadcast::piecesFrom(numbered({4, 5, 6}), 7)), QList<int>());
    // Missed some.
    QCOMPARE(numbersOf(broadcast::piecesFrom(numbered({14, 15, 16}), 7)), QList<int>({14, 15, 16}));
    // An old copy of the list, and a station that started over.
    QCOMPARE(numbersOf(broadcast::piecesFrom(numbered({0, 1, 2}), 4)), QList<int>());
    QCOMPARE(numbersOf(broadcast::piecesFrom(numbered({0, 1, 2}), 900)), QList<int>({1, 2}));
    QCOMPARE(numbersOf(broadcast::piecesFrom({}, 1)), QList<int>());
}

void BroadcastPiecesTest::takesSoundOutOfPackets()
{
    const QByteArray piece = packet(0, true, table("0001c100000001e100"))
        + packet(TableId, true, table("0001c10000e102f000" "1be101f0020909" "0fe102f000"))
        + packet(VideoId, true, timed("picture")) + packet(SoundId, true, timed("one "))
        + packet(VideoId, false, "picture") + packet(SoundId, false, "two ") + packet(SoundId, true, timed("three"));
    QCOMPARE(broadcast::soundInPiece(piece), QByteArray("one two three"));
}

void BroadcastPiecesTest::takesSoundWithoutTags()
{
    const QByteArray sound = QByteArray::fromHex("fff150800c9ffc") + "sound";
    const QByteArray tag = QByteArray::fromHex("49443304000000000003") + "abc";
    QCOMPARE(broadcast::soundInPiece(tag + tag + sound), sound);
}

void BroadcastPiecesTest::findsNoSoundInOtherData()
{
    // Lengths that point past the end, too.
    const QByteArray brokenTables =
        packet(0, true, QByteArray::fromHex("fa01")) + packet(0, true, QByteArray::fromHex("0000ffff"));
    for (const QByteArray& piece : {QByteArray(), QByteArray("<html></html>"), QByteArray("\xFF"), brokenTables,
                                    QByteArray::fromHex("494433040000 7f7f7f7f 00"), QByteArray(400, '\x47')}) {
        QCOMPARE(broadcast::soundInPiece(piece), QByteArray());
    }
}

void BroadcastPiecesTest::tellsPublicAddresses_data()
{
    QTest::addColumn<bool>("isPublic");
    QTest::newRow("93.184.216.34") << true;
    QTest::newRow("2606:2800:220:1::1") << true;
    for (const char* home : {"127.0.0.1", "10.0.0.1", "172.16.4.1", "192.168.1.1", "169.254.169.254", "100.64.0.1",
                             "0.0.0.0", "::1", "::", "fe80::1", "fd00::1", "fec0::1", "::ffff:192.168.1.1", "224.0.0.1",
                             "255.255.255.255"}) {
        QTest::newRow(home) << false;
    }
}

void BroadcastPiecesTest::tellsPublicAddresses()
{
    QFETCH(const bool, isPublic);
    QCOMPARE(lmp::core::net::isPublicAddress(QHostAddress(QString::fromLatin1(QTest::currentDataTag()))), isPublic);
}

QTEST_GUILESS_MAIN(BroadcastPiecesTest)
#include "tst_broadcast_pieces.moc"
