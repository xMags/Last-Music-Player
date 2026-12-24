#include "core/melometa/SongListStore.h"

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace lmp::core::melometa {

namespace {

Q_LOGGING_CATEGORY(melometaLog, "lmp.melometa")

} // namespace

SongListStore::SongListStore(QString filePath)
    : m_filePath(std::move(filePath))
{
    m_worker.setMaxThreadCount(1);
}

SongListStore::~SongListStore()
{
    m_worker.clear();
    m_worker.waitForDone();
}

QFuture<ListFindings> SongListStore::find(const QString& query)
{
    return QtConcurrent::run(&m_worker, [this, query]() {
        const SongList* songs = list();
        if (songs == nullptr) {
            return ListFindings();
        }
        return ListFindings{.songs = songs->findSongs(query, SongLimit),
                            .artists = songs->findArtists(query, ArtistLimit),
                            .albums = songs->findAlbums(query, AlbumLimit)};
    });
}

QFuture<QList<ListedSong>> SongListStore::songsBy(const QString& artistId, std::size_t limit)
{
    return QtConcurrent::run(&m_worker, [this, artistId, limit]() {
        const SongList* songs = list();
        return songs == nullptr ? QList<ListedSong>() : songs->songsBy(artistId, limit);
    });
}

QFuture<QList<ListedSong>> SongListStore::bestSongs(const QStringList& artistIds)
{
    return QtConcurrent::run(&m_worker, [this, artistIds]() {
        QList<ListedSong> best;
        const SongList* songs = list();
        if (songs == nullptr) {
            return best;
        }
        for (const QString& artistId : artistIds) {
            best.append(songs->songsBy(artistId, 1));
        }
        return best;
    });
}

void SongListStore::warmUp()
{
    m_worker.start([this]() { (void)list(); });
}

void SongListStore::release()
{
    m_worker.start([this]() {
        m_list.reset();
        m_readVersion = {};
    });
}

const SongList* SongListStore::list()
{
    const QFileInfo info(m_filePath);
    const QDateTime version = info.exists() ? info.lastModified() : QDateTime();
    if (!version.isValid()) {
        return m_list ? &*m_list : nullptr;
    }
    // Also after a failed read: a broken file is not read again and again.
    if (version == m_readVersion) {
        return m_list ? &*m_list : nullptr;
    }
    m_readVersion = version;

    QFile file(m_filePath);
    if (info.size() > SongList::MaxPackedBytes || !file.open(QIODevice::ReadOnly)) {
        qCWarning(melometaLog) << "The song list could not be opened.";
        return m_list ? &*m_list : nullptr;
    }
    const QByteArray packed = file.readAll();
    // Windows does not let an open file be replaced.
    file.close();
    Result<SongList> read = SongList::read(packed);
    if (!read) {
        qCWarning(melometaLog) << "The song list could not be read:" << read.failure().detail;
        return m_list ? &*m_list : nullptr;
    }
    m_list.emplace(std::move(read).value());
    return &*m_list;
}

} // namespace lmp::core::melometa
