#include <QObject>
#include <QString>
#include <QTest>

#include "core/playback/HttpStreamDownloader.h"

// The file name extension a fetched stream gets from its content type.
class StreamExtensionTest : public QObject {
    Q_OBJECT

private slots:
    void followsTheContentType_data();
    void followsTheContentType();
};

void StreamExtensionTest::followsTheContentType_data()
{
    QTest::addColumn<QString>("contentType");
    QTest::addColumn<QString>("extension");
    QTest::newRow("mpeg, any case") << QStringLiteral("audio/MPEG") << QStringLiteral(".mp3");
    QTest::newRow("mp4 with codecs") << QStringLiteral("audio/mp4; codecs=mp4a") << QStringLiteral(".m4a");
    QTest::newRow("webm") << QStringLiteral("audio/webm") << QStringLiteral(".webm");
    QTest::newRow("ogg with codecs") << QStringLiteral("audio/ogg; codecs=opus") << QStringLiteral(".ogg");
    QTest::newRow("unknown") << QStringLiteral("application/octet-stream") << QStringLiteral(".bin");
}

void StreamExtensionTest::followsTheContentType()
{
    QFETCH(QString, contentType);
    QFETCH(QString, extension);
    QCOMPARE(lmp::core::streamExtensionForContentType(contentType), extension);
}

QTEST_GUILESS_MAIN(StreamExtensionTest)
#include "tst_stream_extension.moc"
