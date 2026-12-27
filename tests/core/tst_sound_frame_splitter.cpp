#include <QTest>

#include "core/playback/SoundFrameSplitter.h"

using lmp::core::SoundFrame;
using lmp::core::SoundFrameSplitter;
using lmp::platform::AudioCodec;

namespace {

QByteArray filled(const QByteArray& header, qsizetype size)
{
    return header + QByteArray(size - header.size(), '\x11');
}

// 128 kbps at 44.1 kHz, mono.
QByteArray mp3Frame()
{
    return filled(QByteArray::fromHex("fffb90c0"), 417);
}

// 100 bytes at 44.1 kHz, stereo.
QByteArray aacFrame()
{
    return filled(QByteArray::fromHex("fff150800c9ffc"), 100);
}

} // namespace

class SoundFrameSplitterTest : public QObject {
    Q_OBJECT

private slots:
    void readsBothKinds();
    void joinsInTheMiddle();
    void takesAnyPieces();
    void findsItsWayBack();
    void tellsWhenTheSoundChanges();
    void findsNothingInOtherData();
};

void SoundFrameSplitterTest::readsBothKinds()
{
    const QList<SoundFrame> mp3 = SoundFrameSplitter().split(mp3Frame().repeated(3));
    QCOMPARE(mp3.size(), 3);
    QCOMPARE(mp3.first().bytes, mp3Frame());
    QCOMPARE(mp3.first().codec, AudioCodec::Mp3);
    QCOMPARE(mp3.first().sampleRateHz, 44100);
    QCOMPARE(mp3.first().channels, 1);
    QCOMPARE(mp3.first().samples, 1152);

    const QList<SoundFrame> aac = SoundFrameSplitter().split(aacFrame().repeated(3));
    QCOMPARE(aac.first().bytes, aacFrame());
    QCOMPARE(aac.first().codec, AudioCodec::Aac);
    QCOMPARE(aac.first().sampleRateHz, 44100);
    QCOMPARE(aac.first().channels, 2);
    QCOMPARE(aac.first().samples, 1024);
}

void SoundFrameSplitterTest::joinsInTheMiddle()
{
    const QByteArray stream = mp3Frame().last(200) + mp3Frame().repeated(4);
    QCOMPARE(SoundFrameSplitter().split(stream).first().bytes, mp3Frame());
}

void SoundFrameSplitterTest::takesAnyPieces()
{
    const QByteArray stream = aacFrame().repeated(20);
    SoundFrameSplitter splitter;
    qsizetype count = 0;
    for (const char byte : stream) {
        count += splitter.split(QByteArray(1, byte)).size();
    }
    QCOMPARE(count, 20);
}

void SoundFrameSplitterTest::findsItsWayBack()
{
    SoundFrameSplitter splitter;
    QCOMPARE(splitter.split(aacFrame().repeated(3) + QByteArray("\xff\xf1 lost", 7)).size(), 3);
    // The damaged part claims to be 891 bytes long, so that much has to come first.
    QCOMPARE(splitter.split(aacFrame().repeated(20)).size(), 20);
}

void SoundFrameSplitterTest::tellsWhenTheSoundChanges()
{
    const QList<SoundFrame> frames = SoundFrameSplitter().split(aacFrame().repeated(2) + mp3Frame().repeated(3));
    QVERIFY(!frames.last().soundsLike(frames.first()));
    QCOMPARE(frames.last().codec, AudioCodec::Mp3);
}

void SoundFrameSplitterTest::findsNothingInOtherData()
{
    QVERIFY(SoundFrameSplitter().split("#EXTM3U\n#EXTINF:6,\n1.ts\n").isEmpty());
    QVERIFY(SoundFrameSplitter().split(QByteArray(5000, '\xff')).isEmpty());
    // Alone it could be anything.
    QVERIFY(SoundFrameSplitter().split(mp3Frame() + QByteArray(500, '\0')).isEmpty());
}

QTEST_GUILESS_MAIN(SoundFrameSplitterTest)
#include "tst_sound_frame_splitter.moc"
