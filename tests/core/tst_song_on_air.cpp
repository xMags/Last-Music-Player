#include <QTest>

#include "core/broadcast/SongOnAir.h"
#include "core/broadcast/SongTitleSplitter.h"

using lmp::core::broadcast::songOnAir;
using lmp::core::broadcast::SongTitleSplitter;

namespace {

constexpr int kSoundBytes = 8;

// A note as a station sends it: its length in steps of 16, then the text.
[[nodiscard]] QByteArray note(QByteArray text)
{
    const qsizetype steps = (text.size() + 15) / 16;
    text.append(steps * 16 - text.size(), '\0');
    return static_cast<char>(steps) + text;
}

[[nodiscard]] QByteArray titled(const QByteArray& title)
{
    return note("StreamTitle='" + title + "';StreamUrl='';");
}

} // namespace

class SongOnAirTest : public QObject {
    Q_OBJECT

private slots:
    void leavesSoundWithoutNotesAlone();
    void takesTheNotesOutHoweverTheyArrive_data();
    void takesTheNotesOutHoweverTheyArrive();
    void keepsTheTitleUntilAnotherOneComes();
    void readsTheTitle_data();
    void readsTheTitle();
    void showsOnlyTheSong_data();
    void showsOnlyTheSong();
};

void SongOnAirTest::leavesSoundWithoutNotesAlone()
{
    SongTitleSplitter splitter;
    QCOMPARE(splitter.split("any sound at all"), QByteArray("any sound at all"));
    QCOMPARE(splitter.title(), QString());
}

void SongOnAirTest::takesTheNotesOutHoweverTheyArrive_data()
{
    QTest::addColumn<int>("bytesAtOnce");
    QTest::newRow("one by one") << 1;
    QTest::newRow("across the edges") << 5;
    QTest::newRow("exactly one stretch of sound") << kSoundBytes;
    QTest::newRow("all at once") << 10000;
}

void SongOnAirTest::takesTheNotesOutHoweverTheyArrive()
{
    QFETCH(int, bytesAtOnce);
    const QByteArray sent = "12345678" + titled("Asha - One") + "abcdefgh" + note({}) + "ABCDEFGH"
                            + titled("Asha - Two") + "end";
    SongTitleSplitter splitter(kSoundBytes);
    QByteArray sound;
    for (qsizetype at = 0; at < sent.size(); at += bytesAtOnce) {
        sound += splitter.split(sent.mid(at, bytesAtOnce));
    }
    QCOMPARE(sound, QByteArray("12345678abcdefghABCDEFGHend"));
    QCOMPARE(splitter.title(), QStringLiteral("Asha - Two"));
}

void SongOnAirTest::keepsTheTitleUntilAnotherOneComes()
{
    SongTitleSplitter splitter(kSoundBytes);
    QCOMPARE(splitter.split("12345678" + titled("Asha - One")), QByteArray("12345678"));
    QCOMPARE(splitter.title(), QStringLiteral("Asha - One"));
    QCOMPARE(splitter.split("12345678" + note({}) + "12345678" + note("StreamUrl='x';")),
             QByteArray("1234567812345678"));
    QCOMPARE(splitter.title(), QStringLiteral("Asha - One"));
    QCOMPARE(splitter.split("12345678" + titled({})), QByteArray("12345678"));
    QCOMPARE(splitter.title(), QString());
}

void SongOnAirTest::readsTheTitle_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::addColumn<QString>("title");
    QTest::newRow("apostrophes") << QByteArray("StreamTitle='Don't Stop 'Til You Get Enough';")
                                 << QStringLiteral("Don't Stop 'Til You Get Enough");
    QTest::newRow("no semicolon") << QByteArray("StreamTitle='Asha - One'") << QStringLiteral("Asha - One");
    QTest::newRow("cut short") << QByteArray("StreamTitle='") << QString();
    QTest::newRow("UTF-8") << QByteArray("StreamTitle='\xE0\xA4\xA8\xE0\xA4\xAE';") << QStringLiteral("नम");
    QTest::newRow("Latin-1") << QByteArray("StreamTitle='Beyonc\xE9 - Halo';") << QStringLiteral("Beyoncé - Halo");
}

void SongOnAirTest::readsTheTitle()
{
    QFETCH(QByteArray, text);
    SongTitleSplitter splitter(kSoundBytes);
    QCOMPARE(splitter.split("12345678" + note(text)), QByteArray("12345678"));
    QTEST(splitter.title(), "title");
}

void SongOnAirTest::showsOnlyTheSong_data()
{
    QTest::addColumn<QString>("sent");
    QTest::addColumn<QString>("shown");
    const auto row = [](const char* sent, const char* shown) {
        QTest::newRow(sent) << QString::fromUtf8(sent) << QString::fromUtf8(shown);
    };
    row("Asha Rao - Neel Gagan", "Asha Rao - Neel Gagan");
    row("  Asha Rao  -  Neel   Gagan ", "Asha Rao - Neel Gagan");
    row("Asha Rao - Best Hits - 38", "Asha Rao - Best Hits - 38");
    row("Asha+Rao+-+Neel+Gagan", "Asha Rao - Neel Gagan");
    row("आशा - नील गगन", "आशा - नील गगन");
    // Of the one who sent the file, not of the song.
    row("songs.example.com - Neel Gagan - songs.example.com", "Neel Gagan");
    row("Asha Rao - Example.com, Ravi - Example.com", "Asha Rao - Ravi");
    row("www.example.net", "");
    // Names with full stops are no addresses.
    row("will.i.am - It's My Birthday", "will.i.am - It's My Birthday");
    row("Mohd.Rafi - Neel Gagan", "Mohd.Rafi - Neel Gagan");
    row("Unknown - Neel Gagan", "Neel Gagan");
    row("Unknown Artist - ???", "");
    row(" - Neel Gagan", "Neel Gagan");
    row("Neel Gagan - ", "Neel Gagan");
    // No songs.
    row("", "");
    row("-", "");
    row("???? ??", "");
    row("104", "");
    row("asha  fm", "");
    row("2026-12-28-2000-en-v1.master", "");
}

void SongOnAirTest::showsOnlyTheSong()
{
    QFETCH(QString, sent);
    QTEST(songOnAir(sent, QStringLiteral("Asha FM")), "shown");
}

QTEST_GUILESS_MAIN(SongOnAirTest)
#include "tst_song_on_air.moc"
