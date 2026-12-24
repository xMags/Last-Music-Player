#include "core/melometa/InstalledLists.h"

#include "core/melometa/DailyLists.h"
#include "core/melometa/HomeCountry.h"
#include "core/melometa/SongList.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QSaveFile>
#include <QThread>

#include <chrono>
#include <utility>

namespace lmp::core::melometa {

namespace {

// Windows refuses to replace a file while it is being read, which takes the
// app a moment.
constexpr int kReplaceAttempts = 5;
constexpr std::chrono::milliseconds kReplacePause{200};

constexpr QLatin1StringView kSha256{"sha256"};
constexpr QLatin1StringView kBytes{"bytes"};
constexpr QLatin1StringView kModified{"modified"};

[[nodiscard]] bool replaceFile(const QString& path, const QByteArray& content)
{
    QSaveFile file(path);
    return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly)
        && file.write(content) == content.size() && file.commit();
}

[[nodiscard]] bool replaceFilePatiently(const QString& path, const QByteArray& content)
{
    for (int attempt = 1; attempt < kReplaceAttempts; ++attempt) {
        if (replaceFile(path, content)) {
            return true;
        }
        QThread::sleep(kReplacePause);
    }
    return replaceFile(path, content);
}

// Empty when the file cannot be read.
[[nodiscard]] QByteArray checksumOf(const QString& path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file)) {
        return {};
    }
    return hash.result().toHex();
}

} // namespace

InstalledLists::InstalledLists(Paths paths)
    : m_paths(std::move(paths))
{
}

QHash<QString, QByteArray> InstalledLists::check()
{
    removeLeftovers();
    const Record remembered = readRecord();
    m_record.clear();
    QHash<QString, QByteArray> checksums;
    for (const QString& path : files()) {
        const QFileInfo file(path);
        Entry entry = entryFor(file, remembered.value(file.fileName()).sha256);
        if (entry.sha256.isEmpty() || entry != remembered.value(file.fileName())) {
            entry.sha256 = checksumOf(path);
        }
        if (!entry.sha256.isEmpty()) {
            m_record.insert(file.fileName(), entry);
            checksums.insert(path, entry.sha256);
        }
    }
    if (m_record != remembered) {
        writeRecord();
    }
    return checksums;
}

Result<void> InstalledLists::install(const QString& path, const ListsIndex::File& announced, const QByteArray& content)
{
    const QByteArray sha256 = QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex();
    if (content.size() != announced.bytes || sha256 != announced.sha256) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("it is not the announced file"));
    }
    if (!isReadable(path, content)) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("it cannot be read"));
    }
    if (!replaceFilePatiently(path, content)) {
        return Failure::of(FailureKind::Storage, QStringLiteral("it could not be written"));
    }

    const QFileInfo file(path);
    m_record.insert(file.fileName(), entryFor(file, sha256));
    writeRecord();
    return {};
}

bool InstalledLists::removeAll()
{
    removeLeftovers();
    m_record.clear();
    QStringList removable = files();
    removable.append(m_paths.record);
    bool removed = true;
    for (const QString& path : std::as_const(removable)) {
        removed = (!QFile::exists(path) || QFile::remove(path)) && removed;
    }
    return removed;
}

QStringList InstalledLists::files() const
{
    QStringList files;
    for (const QString& path : {m_paths.songList, m_paths.dailyLists}) {
        if (QFile::exists(path)) {
            files.append(path);
        }
    }

    const QFileInfo anyCountry(countryListsPath(m_paths.dailyLists, QStringLiteral("??")));
    constexpr qsizetype codeLength = 2;
    for (const QFileInfo& file : anyCountry.dir().entryInfoList({anyCountry.fileName()}, QDir::Files)) {
        if (isCountryCode(file.completeBaseName().right(codeLength))) {
            files.append(file.filePath());
        }
    }
    return files;
}

bool InstalledLists::isReadable(const QString& path, const QByteArray& content) const
{
    return path == m_paths.songList ? SongList::read(content).isOk() : parseDailyLists(content).isOk();
}

void InstalledLists::removeLeftovers() const
{
    // QSaveFile writes to the file's own name with six letters after it.
    const QString unfinished = QStringLiteral(".??????");
    const QFileInfo anyCountry(countryListsPath(m_paths.dailyLists, QStringLiteral("??")));
    for (const QString& path : {m_paths.songList, m_paths.dailyLists, anyCountry.filePath(), m_paths.record}) {
        const QFileInfo file(path);
        for (const QFileInfo& leftover : file.dir().entryInfoList({file.fileName() + unfinished}, QDir::Files)) {
            // One that cannot be removed now goes the next time.
            [[maybe_unused]] const bool removed = QFile::remove(leftover.filePath());
        }
    }
}

InstalledLists::Record InstalledLists::readRecord() const
{
    QFile file(m_paths.record);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    Record record;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    for (auto entry = root.begin(); entry != root.end(); ++entry) {
        const QJsonObject values = entry.value().toObject();
        record.insert(entry.key(), {.sha256 = values.value(kSha256).toString().toLatin1(),
                                    .bytes = values.value(kBytes).toInteger(),
                                    .modifiedMs = values.value(kModified).toInteger()});
    }
    return record;
}

void InstalledLists::writeRecord() const
{
    QJsonObject root;
    for (auto entry = m_record.begin(); entry != m_record.end(); ++entry) {
        root.insert(entry.key(), QJsonObject{{kSha256, QString::fromLatin1(entry->sha256)},
                                             {kBytes, entry->bytes},
                                             {kModified, entry->modifiedMs}});
    }
    // Without a record the lists are only read again at the next start.
    [[maybe_unused]] const bool written = replaceFile(m_paths.record, QJsonDocument(root).toJson());
}

InstalledLists::Entry InstalledLists::entryFor(const QFileInfo& file, const QByteArray& sha256)
{
    return {.sha256 = sha256, .bytes = file.size(), .modifiedMs = file.lastModified().toMSecsSinceEpoch()};
}

} // namespace lmp::core::melometa
