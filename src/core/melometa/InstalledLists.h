#pragma once

#include "core/async/Result.h"
#include "core/melometa/ListsIndex.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QtGlobal>

class QFileInfo;

namespace lmp::core::melometa {

// The list files Melometa reads on this PC (SongListStore, DailyListsStore),
// as the download puts them there. A small record beside them remembers each
// file's checksum, so that only a file somebody else changed is read again to
// find out what it is.
//
// Not thread-safe, and slow: for one worker thread.
class InstalledLists {
public:
    struct Paths {
        QString songList;
        // The countries' files are beside it (countryListsPath).
        QString dailyLists;
        QString record;
    };

    explicit InstalledLists(Paths paths);

    // The SHA-256 of every list there is, by path. Also clears away what an
    // interrupted install left.
    [[nodiscard]] QHash<QString, QByteArray> check();

    // Puts `content` in place of the list at `path` if it is the announced
    // file and the app can read it; otherwise the old list stays.
    [[nodiscard]] Result<void> install(const QString& path, const ListsIndex::File& announced,
                                       const QByteArray& content);

    // Every list and the record. False when one could not be removed.
    [[nodiscard]] bool removeAll();

private:
    // A file as it was when its checksum was taken.
    struct Entry {
        QByteArray sha256;
        qint64 bytes = 0;
        qint64 modifiedMs = 0;

        friend bool operator==(const Entry&, const Entry&) = default;
    };
    // By file name.
    using Record = QHash<QString, Entry>;

    [[nodiscard]] QStringList files() const;
    [[nodiscard]] bool isReadable(const QString& path, const QByteArray& content) const;
    void removeLeftovers() const;
    [[nodiscard]] Record readRecord() const;
    void writeRecord() const;
    [[nodiscard]] static Entry entryFor(const QFileInfo& file, const QByteArray& sha256);

    const Paths m_paths;
    Record m_record;
};

} // namespace lmp::core::melometa
