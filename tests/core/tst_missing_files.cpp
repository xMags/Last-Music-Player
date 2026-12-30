#include "core/library/MissingFiles.h"
#include "core/model/CatalogSourceKey.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using lmp::core::catalogSourceKey;
using lmp::core::MissingFiles;
using lmp::core::Track;

class MissingFilesTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void oneMissingSongShowsTheOthers();
    void aFilePutBackIsForgotten();
    void songsOfTheWebNeedNoFile();

private:
    // A song with a file in the music folder.
    [[nodiscard]] Track addSong(const QString& name);
    [[nodiscard]] static bool writeFile(const QString& path);

    std::unique_ptr<QTemporaryDir> m_folder;
    QList<Track> m_library;
};

void MissingFilesTest::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
    m_library.clear();
}

bool MissingFilesTest::writeFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly);
}

Track MissingFilesTest::addSong(const QString& name)
{
    Track song;
    song.title = name;
    song.sourceKind = QStringLiteral("local");
    song.filePath = m_folder->filePath(name + QStringLiteral(".mp3"));
    if (writeFile(song.filePath)) {
        m_library.append(song);
    }
    return song;
}

void MissingFilesTest::oneMissingSongShowsTheOthers()
{
    const Track kept = addSong(QStringLiteral("kept"));
    const Track lost = addSong(QStringLiteral("lost"));
    const Track lostToo = addSong(QStringLiteral("lost too"));
    QCOMPARE(m_library.size(), 3);
    QVERIFY(QFile::remove(lost.filePath));
    QVERIFY(QFile::remove(lostToo.filePath));
    MissingFiles files([this]() { return m_library; });

    QVERIFY(!files.check(kept));
    QVERIFY(!files.contains(lost));

    QVERIFY(files.check(lost));
    QVERIFY(files.contains(catalogSourceKey(lost)));
    QTRY_VERIFY(files.contains(lostToo));
    QVERIFY(!files.contains(kept));
}

void MissingFilesTest::aFilePutBackIsForgotten()
{
    const Track first = addSong(QStringLiteral("first"));
    const Track second = addSong(QStringLiteral("second"));
    QVERIFY(QFile::remove(first.filePath));
    QVERIFY(QFile::remove(second.filePath));
    MissingFiles files([this]() { return m_library; });
    QVERIFY(files.check(first));
    QTRY_VERIFY(files.contains(second));
    QSignalSpy changed(&files, &MissingFiles::changed);

    // Found by a look at everything that was missing.
    QVERIFY(writeFile(first.filePath));
    files.recheck();
    QTRY_VERIFY(!files.contains(first));
    QVERIFY(files.contains(second));

    // Found by asking for the song.
    QVERIFY(writeFile(second.filePath));
    QVERIFY(!files.check(second));
    QVERIFY(!files.contains(second));
    QCOMPARE(changed.count(), 2);
}

void MissingFilesTest::songsOfTheWebNeedNoFile()
{
    MissingFiles files([]() { return QList<Track>(); });
    Track online;
    online.sourceKind = QStringLiteral("remote");
    online.sourceUrl = QStringLiteral("https://music.example.test/1");
    QVERIFY(!files.check(online));

    // A download that was deleted still streams.
    Track downloaded = online;
    downloaded.sourceKind = QStringLiteral("local");
    downloaded.filePath = m_folder->filePath(QStringLiteral("gone.mp3"));
    QVERIFY(!files.check(downloaded));
    QVERIFY(!files.contains(downloaded));
}

QTEST_GUILESS_MAIN(MissingFilesTest)
#include "tst_missing_files.moc"
