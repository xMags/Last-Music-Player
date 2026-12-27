#include <QObject>
#include <QString>
#include <QTest>

#include "core/library/ShortSongName.h"

class ShortSongNameTest : public QObject {
    Q_OBJECT

private slots:
    void names_data();
    void names();
};

void ShortSongNameTest::names_data()
{
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("name");
    const auto row = [](const QString& title, const QString& name) {
        QTest::newRow(title.toUtf8().constData()) << title << name;
    };
    row(QStringLiteral("Far Song"), QStringLiteral("Far Song"));
    row(QStringLiteral("FAR SONG – A Quiet Anthem | Far Film Returns"), QStringLiteral("FAR SONG"));
    row(QStringLiteral("Far Song || दूर का गाना ,Remote Band, new song"), QStringLiteral("Far Song"));
    row(QStringLiteral("Far Song (From \"Far Film (Hindi)\") [HINDI] #trending"), QStringLiteral("Far Song"));
    row(QStringLiteral("Far Song (Remix)"), QStringLiteral("Far Song"));
    row(QStringLiteral("Far Song ft. A Guest - Official Music Video"), QStringLiteral("Far Song"));
    row(QStringLiteral("Far Song - Remastered 2015"), QStringLiteral("Far Song"));
    row(QStringLiteral("Far Film - Title Track"), QStringLiteral("Far Film"));
    row(QStringLiteral("Remote Band - Far Song"), QStringLiteral("Far Song"));
    row(QStringLiteral("Far Song - A Guest"), QStringLiteral("Far Song"));
    // The song may be on either side here.
    row(QStringLiteral("Far Film - Far Song"), QStringLiteral("Far Film - Far Song"));
    row(QStringLiteral("(I Can't) Go Far"), QStringLiteral("(I Can't) Go Far"));
    row(QStringLiteral("Far-Off Song #9"), QStringLiteral("Far-Off Song #9"));
    row(QStringLiteral("| |"), QStringLiteral("| |"));
}

void ShortSongNameTest::names()
{
    QFETCH(QString, title);
    QFETCH(QString, name);
    QCOMPARE(lmp::core::shortSongName(title, QStringLiteral("Remote Band, A Guest")), name);
}

QTEST_GUILESS_MAIN(ShortSongNameTest)
#include "tst_short_song_name.moc"
