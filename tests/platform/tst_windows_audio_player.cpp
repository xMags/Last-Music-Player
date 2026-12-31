#include <QByteArray>
#include <QDataStream>
#include <QElapsedTimer>
#include <QFile>
#include <QList>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <cmath>
#include <optional>
#include <utility>

#include "platform/windows/WindowsAudioPlayer.h"

#include <windows.h>
#include <objbase.h>

using lmp::platform::BroadcastReach;
using lmp::platform::IAudioPlayer;
using lmp::platform::windows::WindowsAudioPlayer;

namespace {

using State = IAudioPlayer::State;
using ErrorKind = IAudioPlayer::ErrorKind;

// Long enough for a slow audio device to open, short enough to fail quickly.
constexpr int EventTimeoutMs = 10000;

// Everything the player reported, in order.
class EventLog : public QObject {
public:
    enum class Type { State, Position, Duration, Error };
    struct Event {
        quint64 loadId = 0;
        Type type = Type::State;
        State state = State::Idle;
        double seconds = 0.0;
        ErrorKind error = ErrorKind::Unknown;
    };

    explicit EventLog(IAudioPlayer& player)
    {
        connect(&player, &IAudioPlayer::stateChanged, this, [this](quint64 id, State state) {
            events.append({id, Type::State, state, 0.0, ErrorKind::Unknown});
        });
        connect(&player, &IAudioPlayer::positionChanged, this, [this](quint64 id, double seconds) {
            events.append({id, Type::Position, State::Idle, seconds, ErrorKind::Unknown});
        });
        connect(&player, &IAudioPlayer::durationChanged, this, [this](quint64 id, double seconds) {
            events.append({id, Type::Duration, State::Idle, seconds, ErrorKind::Unknown});
        });
        connect(&player, &IAudioPlayer::errorOccurred, this,
                [this](quint64 id, ErrorKind kind, const QString&) {
                    events.append({id, Type::Error, State::Idle, 0.0, kind});
                });
    }

    [[nodiscard]] QList<State> states(quint64 loadId, qsizetype from = 0) const
    {
        QList<State> result;
        for (qsizetype i = from; i < events.size(); ++i) {
            if (events[i].loadId == loadId && events[i].type == Type::State) {
                result.append(events[i].state);
            }
        }
        return result;
    }

    [[nodiscard]] bool reached(quint64 loadId, State state) const
    {
        return states(loadId).contains(state);
    }

    [[nodiscard]] bool finished(quint64 loadId) const
    {
        return reached(loadId, State::Ended) || reached(loadId, State::Error);
    }

    [[nodiscard]] std::optional<ErrorKind> error(quint64 loadId) const
    {
        for (const Event& event : events) {
            if (event.loadId == loadId && event.type == Type::Error) {
                return event.error;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] double lastDuration(quint64 loadId) const
    {
        double duration = 0.0;
        for (const Event& event : events) {
            if (event.loadId == loadId && event.type == Type::Duration) {
                duration = event.seconds;
            }
        }
        return duration;
    }

    // The position reported together with the first Playing state.
    [[nodiscard]] std::optional<double> positionAtPlaying(quint64 loadId) const
    {
        bool playing = false;
        for (const Event& event : events) {
            if (event.loadId != loadId) {
                continue;
            }
            if (event.type == Type::State && event.state == State::Playing) {
                playing = true;
            } else if (playing && event.type == Type::Position) {
                return event.seconds;
            }
        }
        return std::nullopt;
    }

    QList<Event> events;
};

// One second of 16-bit mono silence at 44100 Hz.
[[nodiscard]] QByteArray silentWav()
{
    constexpr quint32 SampleRate = 44100;
    constexpr quint16 Channels = 1;
    constexpr quint16 BitsPerSample = 16;
    constexpr quint16 BlockAlign = Channels * BitsPerSample / 8;
    constexpr quint32 DataSize = SampleRate * BlockAlign;

    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32{36 + DataSize};
    out.writeRawData("WAVE", 4);
    out.writeRawData("fmt ", 4);
    out << quint32{16} << quint16{1} << Channels << SampleRate << quint32{SampleRate * BlockAlign}
        << BlockAlign << BitsPerSample;
    out.writeRawData("data", 4);
    out << DataSize;
    bytes.append(QByteArray(static_cast<qsizetype>(DataSize), '\0'));
    return bytes;
}

// MP3 at 128 kbps and 44.1 kHz.
constexpr char MonoHeader[] = "fffb90c0";
constexpr char StereoHeader[] = "fffb9000";

// Silence as a station sends it.
[[nodiscard]] QByteArray silentMp3(double seconds, const char* frameHeader = MonoHeader)
{
    constexpr qsizetype FrameBytes = 417;
    constexpr double FrameSeconds = 1152.0 / 44100.0;
    const QByteArray header = QByteArray::fromHex(frameHeader);
    const QByteArray frame = header + QByteArray(FrameBytes - header.size(), '\0');
    return frame.repeated(static_cast<qsizetype>(seconds / FrameSeconds));
}

// A fifth of a second of 16-bit mono silence at 44100 Hz, as FLAC and as ALAC in an MP4 file.
[[nodiscard]] QByteArray silentFlac()
{
    return QByteArray::fromBase64(
        "ZkxhQwAAACIEAAQAAAALAAANCsRA8AAAInSILHAppQl3abhb0Xb1dSaEhAAADgYAAABmZm1wZWcAAAAA//ipCABQAAAAA5//"
        "+KkIAVcAAABv5//4qQgCXgAAANtv//ipCANZAAAAtxf/+KkIBEwAAAAyev/4qQgFSwAAAF4C//ipCAZCAAAA6or/+KkIB0UA"
        "AACG8v/4eQgIAnNEAAAA+Y4=");
}

[[nodiscard]] QByteArray silentAlac()
{
    return QByteArray::fromBase64(
        "AAAAHGZ0eXBNNEEgAAACAE00QSBpc29taXNvMgAAAAhmcmVlAAAARW1kYXQAAAAAAA8IAQAAAAAAAAD/h//wAAAAAAAPCAEA"
        "AAAAAAAA/4f/8AAAEAAABOgAAA8IAQAAAAAAAAD/gTnwAAACmm1vb3YAAABsbXZoZAAAAAAAAAAAAAAAAAAArEQAACJ0AAEA"
        "AAEAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAQAAAAAAAAAAAAAAAAAAQAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
        "AAAAAAIAAAHpdHJhawAAAFx0a2hkAAAAAwAAAAAAAAAAAAAAAQAAAAAAACJ0AAAAAAAAAAAAAAABAQAAAAABAAAAAAAAAAAA"
        "AAAAAAAAAQAAAAAAAAAAAAAAAAAAQAAAAAAAAAAAAAAAAAAAJGVkdHMAAAAcZWxzdAAAAAAAAAABAAAidAAAAAAAAQAAAAAB"
        "YW1kaWEAAAAgbWRoZAAAAAAAAAAAAAAAAAAArEQAACJ0VcQAAAAAAC1oZGxyAAAAAAAAAABzb3VuAAAAAAAAAAAAAAAAU291"
        "bmRIYW5kbGVyAAAAAQxtaW5mAAAAEHNtaGQAAAAAAAAAAAAAACRkaW5mAAAAHGRyZWYAAAAAAAAAAQAAAAx1cmwgAAAAAQAA"
        "ANBzdGJsAAAAWHN0c2QAAAAAAAAAAQAAAEhhbGFjAAAAAAAAAAEAAAAAAAAAAAABABAAAAAArEQAAAAAACRhbGFjAAAAAAAA"
        "EAAAECgKDgEAAAAAIAQACsRAAACsRAAAACBzdHRzAAAAAAAAAAIAAAACAAAQAAAAAAEAAAJ0AAAAHHN0c2MAAAAAAAAAAQAA"
        "AAEAAAADAAAAAQAAACBzdHN6AAAAAAAAAAAAAAADAAAAEwAAABMAAAAXAAAAFHN0Y28AAAAAAAAAAQAAACwAAAA9dWR0YQAA"
        "ADVtZXRhAAAAAAAAACFoZGxyAAAAAAAAAABtZGlyYXBwbAAAAAAAAAAAAAAAAAhpbHN0");
}

// Answers every request with the same first bytes and keeps the line open.
class LocalStation : public QTcpServer {
public:
    explicit LocalStation(QByteArray answer)
    {
        connect(this, &QTcpServer::newConnection, this, [this, answer = std::move(answer)]() {
            m_listener = nextPendingConnection();
            connect(m_listener, &QTcpSocket::readyRead, m_listener, [listener = m_listener, answer]() {
                if (listener->readAll().contains("\r\n\r\n")) {
                    listener->write(answer);
                }
            });
        });
        isListening = listen(QHostAddress::LocalHost);
    }

    [[nodiscard]] QUrl address() const { return QUrl(QStringLiteral("http://127.0.0.1:%1/live").arg(serverPort())); }
    void send(const QByteArray& sound) { m_listener->write(sound); }
    void hangUp() { m_listener->disconnectFromHost(); }

    bool isListening = false;

private:
    QTcpSocket* m_listener = nullptr;
};

// Made by tests/data/sound/make_samples.py.
[[nodiscard]] QUrl soundSample(const char* name)
{
    return QUrl::fromLocalFile(QFINDTESTDATA(QStringLiteral("../data/sound/") + QLatin1StringView(name)));
}

constexpr auto SoundAnswer = "HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nConnection: close\r\n\r\n";

} // namespace

class WindowsAudioPlayerTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void autoplayPlaysToTheEnd();
    void seekThenPlayFinishesFromThere();
    void aSlowerRateTakesLonger();
    void supersededLoadIsNotReported();
    void unsupportedAddressFails();
    void filesWithAnyNameOpen_data();
    void filesWithAnyNameOpen();
    void reportsTheFormatBeforeReady();
    void losslessFilesAreNamed_data();
    void losslessFilesAreNamed();
    void filesTheSystemCanNotPlayDoPlay_data();
    void filesTheSystemCanNotPlayDoPlay();
    void aJumpInSuchAFileIsKept();
    void suchAFileStartsWhereAsked();
    void aFileTheSystemRefusesIsTriedAgain();
    void aFileNobodyCanPlayFails();
    void aLaterLoadWinsOverAFileBeingOpened();
    void aBroadcastPlaysUntilItStops();
    void aBroadcastOfAnotherKindOpensToo();
    void aBroadcastThatIsRefusedFails();
    void aBroadcastFromTheInternetStaysThere_data();
    void aBroadcastFromTheInternetStaysThere();
    void aBroadcastWaitsForPlay();
    void aBroadcastMayChangeWhileItOpens();

private:
    QTemporaryDir m_folder;
    QUrl m_silence;
    bool m_apartment = false;
};

void WindowsAudioPlayerTest::initTestCase()
{
    // The application's GUI thread is a single-threaded apartment (Qt sets it
    // up for the window); run the player in the same kind of apartment.
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    QVERIFY2(SUCCEEDED(apartment), "the test thread must be able to enter an apartment");
    m_apartment = true;

    QVERIFY(m_folder.isValid());
    QFile file(m_folder.filePath(QStringLiteral("silence.wav")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray wav = silentWav();
    QCOMPARE(file.write(wav), wav.size());
    file.close();
    m_silence = QUrl::fromLocalFile(file.fileName());
}

void WindowsAudioPlayerTest::cleanupTestCase()
{
    if (m_apartment) {
        CoUninitialize();
    }
}

void WindowsAudioPlayerTest::autoplayPlaysToTheEnd()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);

    const quint64 id = player.open(m_silence, true, 0.0);
    QVERIFY(id != 0);
    QCOMPARE(player.currentLoadId(), id);
    QVERIFY2(log.events.isEmpty(), "nothing is reported from inside open()");

    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY2(!log.error(id), "the silent file must play");

    const QList<State> expected{State::Loading, State::Paused, State::Playing, State::Ended};
    QCOMPARE(log.states(id), expected);
    const double duration = log.lastDuration(id);
    QVERIFY2(duration >= 0.9 && duration <= 1.1, qPrintable(QString::number(duration)));
    QCOMPARE(player.state(), State::Ended);
}

void WindowsAudioPlayerTest::seekThenPlayFinishesFromThere()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);

    const quint64 id = player.open(m_silence, false, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Paused) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(id));
    // Without autoplay it stays paused.
    QTest::qWait(300);
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Paused}));

    player.seek(0.5);
    QVERIFY(!log.events.isEmpty());
    QCOMPARE(log.events.last().type, EventLog::Type::Position);
    QCOMPARE(log.events.last().seconds, 0.5);

    QElapsedTimer clock;
    clock.start();
    player.play();
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(id));
    QCOMPARE(log.states(id),
             (QList<State>{State::Loading, State::Paused, State::Playing, State::Ended}));

    // Playing resumed from the sought position, not from the start.
    const std::optional<double> resumedAt = log.positionAtPlaying(id);
    QVERIFY(resumedAt.has_value());
    QVERIFY2(*resumedAt >= 0.4, qPrintable(QString::number(*resumedAt)));
    QCOMPARE(log.events.last().type, EventLog::Type::State);
    // Ended comes right after the position at the full duration.
    const EventLog::Event& atEnd = log.events[log.events.size() - 2];
    QCOMPARE(atEnd.type, EventLog::Type::Position);
    QVERIFY(atEnd.seconds >= 0.9);
}

void WindowsAudioPlayerTest::aSlowerRateTakesLonger()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);

    // Set before the source is open, which starts at its own speed.
    player.setRate(0.5);
    const quint64 id = player.open(m_silence, true, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Playing) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QElapsedTimer clock;
    clock.start();
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    QVERIFY(!log.error(id));
    // The file holds one second.
    QVERIFY2(clock.elapsed() > 1500, qPrintable(QString::number(clock.elapsed())));
}

void WindowsAudioPlayerTest::supersededLoadIsNotReported()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);

    const quint64 first = player.open(m_silence, true, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(first, State::Playing) || log.finished(first),
                             EventTimeoutMs);
    if (log.error(first) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(first));

    const qsizetype replacedAt = log.events.size();
    const quint64 second = player.open(m_silence, false, 0.0);
    QVERIFY(second > first);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(second, State::Paused) || log.finished(second),
                             EventTimeoutMs);
    // Long enough for the first load to have reached its end had it lived on.
    QTest::qWait(1500);

    for (qsizetype i = replacedAt; i < log.events.size(); ++i) {
        QCOMPARE(log.events[i].loadId, second);
    }
    QCOMPARE(log.states(second), (QList<State>{State::Loading, State::Paused}));
    QCOMPARE(player.state(), State::Paused);
}

void WindowsAudioPlayerTest::unsupportedAddressFails()
{
    WindowsAudioPlayer player;
    EventLog log(player);

    const quint64 id = player.open(QUrl(QStringLiteral("ftp://example.invalid/a.wav")), true, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    QCOMPARE(log.error(id), std::optional<ErrorKind>(ErrorKind::SourceNotSupported));
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Error}));

    // Commands after a failure do nothing.
    const qsizetype before = log.events.size();
    player.play();
    player.seek(0.2);
    QCOMPARE(log.events.size(), before);
}

void WindowsAudioPlayerTest::filesWithAnyNameOpen_data()
{
    QTest::addColumn<QString>("name");
    // A downloaded song's title, a library file named in Hindi, and the two
    // characters a file address must still encode.
    QTest::newRow("curly apostrophe") << QStringLiteral("Let’s Go! (x).wav");
    QTest::newRow("Devanagari") << QStringLiteral("तुम ही हो.wav");
    QTest::newRow("hash and percent") << QStringLiteral("Track #1 100% done.wav");
    QTest::newRow("escape-like text") << QStringLiteral("a%20b.wav");
}

// A file opens whatever its name holds (the player was handed percent-encoded
// UTF-8, which it read as missing files: 0x80070002).
void WindowsAudioPlayerTest::filesWithAnyNameOpen()
{
    QFETCH(QString, name);
    const QString path = m_folder.filePath(name);
    QFile::remove(path);
    QVERIFY(QFile::copy(m_silence.toLocalFile(), path));

    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    const quint64 id = player.open(QUrl::fromLocalFile(path), false, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Paused) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY2(!log.error(id), qPrintable(name));
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Paused}));
}

void WindowsAudioPlayerTest::reportsTheFormatBeforeReady()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    QList<lmp::platform::AudioFormat> formats;
    qsizetype formatAt = -1;
    connect(&player, &IAudioPlayer::formatChanged, this,
            [&formats, &formatAt, &log](quint64, const lmp::platform::AudioFormat& format) {
                formats.append(format);
                formatAt = log.events.size();
            });

    const quint64 id = player.open(m_silence, false, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Paused) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QCOMPARE(formats.size(), 1);
    QCOMPARE(formats.first().codec, lmp::platform::AudioCodec::Pcm);
    QCOMPARE(formats.first().bitsPerSample, 16);
    QCOMPARE(formats.first().sampleRateHz, 44100);
    QCOMPARE(formats.first().channels, 1);
    // Before the Paused that means "ready".
    QCOMPARE(log.states(id, formatAt), QList<State>{State::Paused});
}

void WindowsAudioPlayerTest::losslessFilesAreNamed_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QByteArray>("sound");
    QTest::addColumn<lmp::platform::AudioCodec>("codec");
    QTest::newRow("flac") << QStringLiteral("silence.flac") << silentFlac() << lmp::platform::AudioCodec::Flac;
    QTest::newRow("alac") << QStringLiteral("silence.m4a") << silentAlac() << lmp::platform::AudioCodec::Alac;
}

void WindowsAudioPlayerTest::losslessFilesAreNamed()
{
    QFETCH(const QString, fileName);
    QFETCH(const QByteArray, sound);
    QFETCH(const lmp::platform::AudioCodec, codec);
    QFile file(m_folder.filePath(fileName));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(sound), sound.size());
    file.close();

    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    QList<lmp::platform::AudioFormat> formats;
    connect(&player, &IAudioPlayer::formatChanged, this,
            [&formats](quint64, const lmp::platform::AudioFormat& format) { formats.append(format); });

    const quint64 id = player.open(QUrl::fromLocalFile(file.fileName()), false, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Paused) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QCOMPARE(formats.size(), 1);
    QCOMPARE(formats.first().codec, codec);
    QCOMPARE(formats.first().bitsPerSample, 16);
    QCOMPARE(formats.first().sampleRateHz, 44100);
}

void WindowsAudioPlayerTest::filesTheSystemCanNotPlayDoPlay_data()
{
    using lmp::platform::AudioCodec;
    QTest::addColumn<AudioCodec>("codec");
    QTest::addColumn<int>("rate");
    QTest::addColumn<double>("seconds");
    QTest::newRow("fast.ape") << AudioCodec::Ape << 8000 << 2.5;
    QTest::newRow("tagged.wv") << AudioCodec::WavPack << 8000 << 2.5;
    QTest::newRow("tagged.aiff") << AudioCodec::Pcm << 8000 << 2.5;
    QTest::newRow("tone.dts") << AudioCodec::Dts << 48000 << 1.5;
    QTest::newRow("tone.dsf") << AudioCodec::Dsd << 2822400 << 0.244;
}

void WindowsAudioPlayerTest::filesTheSystemCanNotPlayDoPlay()
{
    QFETCH(const lmp::platform::AudioCodec, codec);
    QFETCH(const int, rate);
    QFETCH(const double, seconds);
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    QList<lmp::platform::AudioFormat> formats;
    connect(&player, &IAudioPlayer::formatChanged, this,
            [&formats](quint64, const lmp::platform::AudioFormat& format) { formats.append(format); });

    const quint64 id = player.open(soundSample(QTest::currentDataTag()), true, 0.0);
    QVERIFY2(log.events.isEmpty(), "nothing is reported from inside open()");
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(id));
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Paused, State::Playing, State::Ended}));
    QVERIFY(std::abs(log.lastDuration(id) - seconds) < 0.05);
    // What the file holds, not what comes out of the decoder.
    QCOMPARE(formats.size(), 1);
    QCOMPARE(formats.first().codec, codec);
    QCOMPARE(formats.first().sampleRateHz, rate);
}

void WindowsAudioPlayerTest::aJumpInSuchAFileIsKept()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    const quint64 id = player.open(soundSample("normal.ape"), false, 0.0);
    // Asked while the file is still being opened.
    player.play();
    player.pause();
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Paused) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QTest::qWait(300);
    QCOMPARE(player.state(), State::Paused);

    player.seek(1.5);
    QElapsedTimer clock;
    clock.start();
    player.play();
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    QVERIFY(!log.error(id));
    const std::optional<double> resumedAt = log.positionAtPlaying(id);
    QVERIFY(resumedAt && *resumedAt >= 1.4);
    // One second was left of two and a half.
    QVERIFY2(clock.elapsed() > 700 && clock.elapsed() < 2300, qPrintable(QString::number(clock.elapsed())));
}

void WindowsAudioPlayerTest::suchAFileStartsWhereAsked()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    const quint64 id = player.open(soundSample("tagged.wv"), true, 1.5);
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(id));
    const std::optional<double> startedAt = log.positionAtPlaying(id);
    QVERIFY(startedAt && *startedAt >= 1.4);
}

// The way an OGG file goes on a PC without the add-on for it.
void WindowsAudioPlayerTest::aFileTheSystemRefusesIsTriedAgain()
{
    const QString disguised = m_folder.filePath(QStringLiteral("really wavpack.ogg"));
    QVERIFY(QFile::copy(soundSample("tagged.wv").toLocalFile(), disguised));
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    const quint64 id = player.open(QUrl::fromLocalFile(disguised), true, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY2(!log.error(id), "the refusal is not reported");
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Paused, State::Playing, State::Ended}));
}

void WindowsAudioPlayerTest::aFileNobodyCanPlayFails()
{
    for (const QString& name : {QStringLiteral("text.ape"), QStringLiteral("text.mp3")}) {
        QFile file(m_folder.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not really audio");
        file.close();
        WindowsAudioPlayer player;
        EventLog log(player);
        const quint64 id = player.open(QUrl::fromLocalFile(file.fileName()), true, 0.0);
        QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
        QTest::qWait(100);
        QCOMPARE(log.states(id).count(State::Error), 1);
        QVERIFY(!log.reached(id, State::Playing));
    }
}

void WindowsAudioPlayerTest::aLaterLoadWinsOverAFileBeingOpened()
{
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    const quint64 first = player.open(soundSample("fast.ape"), true, 0.0);
    const quint64 second = player.open(m_silence, true, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(second), EventTimeoutMs);
    if (log.error(second) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(second));
    QVERIFY(!log.reached(first, State::Playing));
    QVERIFY(!log.reached(first, State::Error));
}

void WindowsAudioPlayerTest::aBroadcastPlaysUntilItStops()
{
    LocalStation station(SoundAnswer + silentMp3(2.5));
    QVERIFY(station.isListening);
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    QList<lmp::platform::AudioFormat> formats;
    connect(&player, &IAudioPlayer::formatChanged, this,
            [&formats](quint64, const lmp::platform::AudioFormat& format) { formats.append(format); });

    const quint64 id = player.openBroadcast(station.address(), BroadcastReach::Anywhere, true);
    QVERIFY2(log.events.isEmpty(), "nothing is reported from inside openBroadcast()");
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Playing) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(id));
    QCOMPARE(formats.size(), 1);
    QCOMPARE(formats.first().codec, lmp::platform::AudioCodec::Mp3);

    station.send(silentMp3(1.0));
    station.hangUp();
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Paused, State::Playing, State::Ended}));
}

// Such as a playlist, or a format that has no frames to cut it into.
void WindowsAudioPlayerTest::aBroadcastOfAnotherKindOpensToo()
{
    const QByteArray sound = silentWav();
    LocalStation station("HTTP/1.1 200 OK\r\nContent-Type: audio/wav\r\nContent-Length: "
                         + QByteArray::number(sound.size()) + "\r\n\r\n" + sound);
    QVERIFY(station.isListening);
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);

    const quint64 id = player.openBroadcast(station.address(), BroadcastReach::Anywhere, true);
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Paused, State::Playing, State::Ended}));
}

void WindowsAudioPlayerTest::aBroadcastThatIsRefusedFails()
{
    LocalStation station("HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\n\r\n");
    QVERIFY(station.isListening);
    WindowsAudioPlayer player;
    EventLog log(player);

    const quint64 id = player.openBroadcast(station.address(), BroadcastReach::Anywhere, true);
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    QCOMPARE(log.error(id), std::optional<ErrorKind>(ErrorKind::Network));
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Error}));
}

void WindowsAudioPlayerTest::aBroadcastFromTheInternetStaysThere_data()
{
    QTest::addColumn<bool>("isFile");
    QTest::newRow("a device at home") << false;
    QTest::newRow("a file on this PC") << true;
}

// Strangers enter the addresses that are opened like this.
void WindowsAudioPlayerTest::aBroadcastFromTheInternetStaysThere()
{
    QFETCH(const bool, isFile);
    LocalStation station(SoundAnswer + silentMp3(2.5));
    QVERIFY(station.isListening);
    QSignalSpy visited(&station, &QTcpServer::newConnection);
    WindowsAudioPlayer player;
    EventLog log(player);

    const quint64 id =
        player.openBroadcast(isFile ? m_silence : station.address(), BroadcastReach::InternetOnly, true);
    QTRY_VERIFY_WITH_TIMEOUT(log.finished(id), EventTimeoutMs);
    QCOMPARE(log.error(id), std::optional<ErrorKind>(ErrorKind::Network));
    QCOMPARE(log.states(id), (QList<State>{State::Loading, State::Error}));
    QCOMPARE(visited.count(), 0);
}

// What played before must not come back when play arrives early.
void WindowsAudioPlayerTest::aBroadcastWaitsForPlay()
{
    LocalStation station(SoundAnswer + silentMp3(0.5));
    QVERIFY(station.isListening);
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);

    const quint64 song = player.open(m_silence, false, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(song, State::Paused) || log.finished(song), EventTimeoutMs);
    if (log.error(song) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    const quint64 id = player.openBroadcast(station.address(), BroadcastReach::Anywhere, false);
    player.play();
    QTest::qWait(500);
    QCOMPARE(log.states(id), QList<State>{State::Loading});
    QCOMPARE(log.states(song).last(), State::Paused);

    station.send(silentMp3(3.0));
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Playing), EventTimeoutMs);
}

// Such as an advert at the start, in mono, before the programme in stereo.
void WindowsAudioPlayerTest::aBroadcastMayChangeWhileItOpens()
{
    LocalStation station(SoundAnswer + silentMp3(0.5) + silentMp3(3.0, StereoHeader));
    QVERIFY(station.isListening);
    WindowsAudioPlayer player;
    player.setVolume(0.0);
    EventLog log(player);
    QList<lmp::platform::AudioFormat> formats;
    connect(&player, &IAudioPlayer::formatChanged, this,
            [&formats](quint64, const lmp::platform::AudioFormat& format) { formats.append(format); });

    const quint64 id = player.openBroadcast(station.address(), BroadcastReach::Anywhere, true);
    QTRY_VERIFY_WITH_TIMEOUT(log.reached(id, State::Playing) || log.finished(id), EventTimeoutMs);
    if (log.error(id) == ErrorKind::OutputDevice) {
        QSKIP("This machine has no usable audio output device.");
    }
    QVERIFY(!log.error(id));
    QCOMPARE(formats.size(), 1);
    QCOMPARE(formats.first().channels, 2);
}

QTEST_GUILESS_MAIN(WindowsAudioPlayerTest)
#include "tst_windows_audio_player.moc"
