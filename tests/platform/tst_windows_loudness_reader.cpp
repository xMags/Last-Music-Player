#include <QDataStream>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <numbers>
#include <stop_token>

#include "platform/windows/WindowsLoudnessReader.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::platform::windows::WindowsLoudnessReader;

namespace {

// A 16-bit stereo recording of one tone.
[[nodiscard]] QByteArray toneWav(double peakDb, double seconds)
{
    constexpr quint32 SampleRate = 44100;
    constexpr quint16 Channels = 2;
    constexpr quint16 BlockAlign = Channels * 2;
    const auto frames = static_cast<quint32>(seconds * SampleRate);
    const quint32 dataSize = frames * BlockAlign;
    const double peak = 32767.0 * std::pow(10.0, peakDb / 20.0);

    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32{36 + dataSize};
    out.writeRawData("WAVEfmt ", 8);
    out << quint32{16} << quint16{1} << Channels << SampleRate << quint32{SampleRate * BlockAlign} << BlockAlign
        << quint16{16};
    out.writeRawData("data", 4);
    out << dataSize;
    for (quint32 frame = 0; frame < frames; ++frame) {
        const double phase = 2.0 * std::numbers::pi * 997.0 * frame / SampleRate;
        const auto sample = static_cast<qint16>(std::lround(peak * std::sin(phase)));
        out << sample << sample;
    }
    return bytes;
}

} // namespace

class WindowsLoudnessReaderTest : public QObject {
    Q_OBJECT

private slots:
    void aFileIsMeasured();
    void whatIsNoMusicFails();
    void stopsWhenAsked();

private:
    [[nodiscard]] QString write(const QString& name, const QByteArray& bytes);

    QTemporaryDir m_folder;
    WindowsLoudnessReader m_reader;
};

QString WindowsLoudnessReaderTest::write(const QString& name, const QByteArray& bytes)
{
    QFile file(m_folder.filePath(name));
    const bool isWritten = file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    return isWritten ? file.fileName() : QString();
}

void WindowsLoudnessReaderTest::aFileIsMeasured()
{
    const Result<double> loud = m_reader.measure(write(QStringLiteral("loud.wav"), toneWav(-8.0, 4.0)), {});
    QVERIFY2(loud, qPrintable(loud ? QString() : loud.failure().detail));
    QVERIFY2(std::abs(loud.value() + 8.0) < 0.1, qPrintable(QString::number(loud.value())));

    // A name in any language.
    const Result<double> quiet =
        m_reader.measure(write(QString::fromUtf8("\xe0\xa4\x97\xe0\xa5\x80\xe0\xa4\xa4 #1.wav"), toneWav(-24.0, 4.0)), {});
    QVERIFY2(quiet, qPrintable(quiet ? QString() : quiet.failure().detail));
    QVERIFY2(std::abs(quiet.value() + 24.0) < 0.1, qPrintable(QString::number(quiet.value())));
}

void WindowsLoudnessReaderTest::whatIsNoMusicFails()
{
    QVERIFY(!m_reader.measure(m_folder.filePath(QStringLiteral("missing.mp3")), {}));
    QVERIFY(!m_reader.measure(write(QStringLiteral("text.mp3"), "not music at all"), {}));
    QVERIFY(!m_reader.measure(write(QStringLiteral("silent.wav"), toneWav(-200.0, 2.0)), {}));
}

void WindowsLoudnessReaderTest::stopsWhenAsked()
{
    std::stop_source stop;
    stop.request_stop();
    const Result<double> stopped =
        m_reader.measure(write(QStringLiteral("long.wav"), toneWav(-8.0, 4.0)), stop.get_token());
    QVERIFY(!stopped);
    QCOMPARE(stopped.failure().kind, FailureKind::Cancelled);
}

QTEST_GUILESS_MAIN(WindowsLoudnessReaderTest)
#include "tst_windows_loudness_reader.moc"
