#include "core/library/MissingFiles.h"

#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlaybackSourceRouter.h"

#include <QFileInfo>
#include <QMetaObject>

#include <utility>

namespace lmp::core {

namespace {

// A downloaded song whose file is gone still streams.
[[nodiscard]] bool needsItsFile(const Track& track)
{
    return !track.filePath.isEmpty() && !PlaybackSourceRouter::isRemote(track);
}

} // namespace

MissingFiles::MissingFiles(std::function<QList<Track>()> librarySongs, QObject* parent)
    : QObject(parent)
    , m_librarySongs(std::move(librarySongs))
{
    m_worker.setMaxThreadCount(1);
}

MissingFiles::~MissingFiles()
{
    m_worker.waitForDone();
}

bool MissingFiles::contains(const Track& track) const
{
    return !m_paths.isEmpty() && m_paths.contains(catalogSourceKey(track));
}

bool MissingFiles::check(const Track& track)
{
    if (!needsItsFile(track)) {
        return false;
    }

    const QString key = catalogSourceKey(track);
    if (QFileInfo(track.filePath).isFile()) {
        if (m_paths.remove(key)) {
            emit changed();
        }
        return false;
    }

    if (!m_paths.contains(key)) {
        m_paths.insert(key, track.filePath);
        emit changed();
        checkLibrary();
    }
    return true;
}

void MissingFiles::recheck()
{
    if (!m_paths.isEmpty()) {
        lookFor(m_paths);
    }
}

void MissingFiles::checkLibrary()
{
    Paths paths;
    const QList<Track> songs = m_librarySongs();
    for (const Track& song : songs) {
        if (needsItsFile(song)) {
            paths.insert(catalogSourceKey(song), song.filePath);
        }
    }
    lookFor(paths);
}

void MissingFiles::lookFor(const Paths& paths)
{
    m_worker.start([this, paths]() {
        Paths gone;
        Paths there;
        for (auto song = paths.cbegin(); song != paths.cend(); ++song) {
            Paths& found = QFileInfo(song.value()).isFile() ? there : gone;
            found.insert(song.key(), song.value());
        }
        QMetaObject::invokeMethod(this, [this, gone, there]() { onLooked(gone, there); }, Qt::QueuedConnection);
    });
}

void MissingFiles::onLooked(const Paths& gone, const Paths& there)
{
    Paths paths = m_paths;
    paths.insert(gone);
    paths.removeIf([&there](const Paths::iterator& song) { return there.contains(song.key()); });
    if (paths != m_paths) {
        m_paths = std::move(paths);
        emit changed();
    }
}

} // namespace lmp::core
