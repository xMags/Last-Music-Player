#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QThreadPool>

#include <functional>

#include "core/model/Track.h"

namespace lmp::core {

// The songs of this PC whose files are gone while the player is open: deleted, moved, or on
// a drive that was unplugged. A song is noticed when it is asked to play; the rest of the
// library is then checked too, so an emptied folder shows at once. Songs come off the list
// when their files are back.
//
// Lives on the GUI thread. Whole lists are checked on a worker of its own.
class MissingFiles : public QObject {
    Q_OBJECT

public:
    // `librarySongs` reads the library's songs on this PC; called on the GUI thread.
    explicit MissingFiles(std::function<QList<Track>()> librarySongs, QObject* parent = nullptr);
    // Waits for a check that is running.
    ~MissingFiles() override;

    MissingFiles(const MissingFiles&) = delete;
    MissingFiles& operator=(const MissingFiles&) = delete;

    // Whether the song was missing when last looked at; never touches the disk.
    [[nodiscard]] bool contains(const QString& sourceKey) const { return m_paths.contains(sourceKey); }
    [[nodiscard]] bool contains(const Track& track) const;

    // Looks for the song's file now and remembers the answer. True when it is gone; false
    // for a song that plays from the web.
    bool check(const Track& track);
    // Looks again for the files that were missing.
    void recheck();

signals:
    void changed();

private:
    // Each song's file, by source key.
    using Paths = QHash<QString, QString>;

    void checkLibrary();
    void lookFor(const Paths& paths);
    void onLooked(const Paths& gone, const Paths& there);

    std::function<QList<Track>()> m_librarySongs;
    Paths m_paths;
    QThreadPool m_worker;
};

} // namespace lmp::core
