#include <QObject>
#include <QString>
#include <QTest>

#include "core/links/AlbumLink.h"

using lmp::core::links::AlbumLink;
using lmp::core::links::readAlbumLink;

class AlbumLinkTest : public QObject {
    Q_OBJECT

private slots:
    void namesAnAlbumToOpen();
    void namesTheSongToStartAt();
    void refusesAnythingElse_data();
    void refusesAnythingElse();
};

void AlbumLinkTest::namesAnAlbumToOpen()
{
    const AlbumLink album{.albumId = QStringLiteral("Ab12Cd34Ef56Gh78"), .play = false, .trackId = {}};
    QCOMPARE(readAlbumLink(QStringLiteral("lastmusicplayer://open/album/Ab12Cd34Ef56Gh78")), album);
    // A song means nothing to a page that only opens.
    QCOMPARE(readAlbumLink(QStringLiteral("lastmusicplayer://open/album/Ab12Cd34Ef56Gh78?track=a/b")), album);
}

void AlbumLinkTest::namesTheSongToStartAt()
{
    QCOMPARE(readAlbumLink(QStringLiteral("lastmusicplayer://play/album/12345")),
             (AlbumLink{.albumId = QStringLiteral("12345"), .play = true, .trackId = {}}));
    QCOMPARE(readAlbumLink(QStringLiteral("lastmusicplayer://play/album/12345?track=678")),
             (AlbumLink{.albumId = QStringLiteral("12345"), .play = true, .trackId = QStringLiteral("678")}));
}

void AlbumLinkTest::refusesAnythingElse_data()
{
    QTest::addColumn<QString>("text");
    QTest::newRow("nothing") << QString();
    QTest::newRow("another scheme") << QStringLiteral("https://open/album/12345");
    QTest::newRow("another action") << QStringLiteral("lastmusicplayer://install/album/12345");
    QTest::newRow("another kind") << QStringLiteral("lastmusicplayer://open/addon/12345");
    QTest::newRow("no album") << QStringLiteral("lastmusicplayer://open/album");
    QTest::newRow("a path for an id") << QStringLiteral("lastmusicplayer://open/album/..%2F..%2Fsecret");
    QTest::newRow("an address for a song")
        << QStringLiteral("lastmusicplayer://play/album/12345?track=https://bad.test/a.mp3");
    QTest::newRow("a break in the id") << QStringLiteral("lastmusicplayer://open/album/123%0A");
    QTest::newRow("too long") << QStringLiteral("lastmusicplayer://open/album/1?x=")
            + QString(lmp::core::links::LongestLink, QLatin1Char('a'));
}

void AlbumLinkTest::refusesAnythingElse()
{
    QFETCH(const QString, text);
    QVERIFY(!readAlbumLink(text));
}

QTEST_GUILESS_MAIN(AlbumLinkTest)
#include "tst_album_link.moc"
