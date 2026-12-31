#include "core/playback/SongLoudnessFinder.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/IStreamDownloader.h"
#include "core/playback/TrackSourceResolver.h"
#include "platform/ILoudnessReader.h"

#include <QFile>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <utility>

namespace lmp::core {

namespace {

// Longer recordings are talk or whole concerts: much to fetch for little.
constexpr double kLongestSongSeconds = 15.0 * 60.0;
// Songs remembered at most; a forgotten one is only measured again.
constexpr qsizetype kMaxTried = 2000;

template <typename Value>
[[nodiscard]] QFuture<Result<Value>> failed(const Failure& failure)
{
    return QtFuture::makeReadyValueFuture(Result<Value>(failure));
}

} // namespace

SongLoudnessFinder::SongLoudnessFinder(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    m_worker.setMaxThreadCount(1);
}

SongLoudnessFinder::~SongLoudnessFinder()
{
    // A song still under way answers "cancelled" while this is taken apart.
    m_measurements.invalidate();
    m_stop.request_stop();
    m_worker.waitForDone();
}

std::optional<double> SongLoudnessFinder::loudnessOf(const Track& track) const
{
    return m_tried.value(catalogSourceKey(track));
}

void SongLoudnessFinder::findFirstOf(const QList<Track>& songs)
{
    const auto song = std::find_if(songs.cbegin(), songs.cend(), [this](const Track& track) { return isWanted(track); });
    if (m_isBusy || song == songs.cend()) {
        return;
    }
    m_isBusy = true;
    const RequestScope::Token token = m_measurements.next();
    m_deps.sources.resolve(*song)
        .then(this, [this](const Result<TrackSource>& source) {
            return source ? fileOf(source.value()) : failed<QString>(source.failure());
        })
        .unwrap()
        .then(this, [this](const Result<QString>& file) {
            return file ? measureFile(file.value()) : failed<double>(file.failure());
        })
        .unwrap()
        .then(this, [this, token, key = catalogSourceKey(*song)](const Result<double>& loudness) {
            finish(token, key, loudness);
        })
        .onCanceled(this, [this, token, key = catalogSourceKey(*song)]() {
            finish(token, key, Failure::of(FailureKind::Cancelled));
        });
}

bool SongLoudnessFinder::isWanted(const Track& track) const
{
    const QString key = catalogSourceKey(track);
    return !key.isEmpty() && !m_tried.contains(key) && track.durationSeconds <= kLongestSongSeconds
        && !addon::isStation(track) && !addon::isEpisode(track);
}

QFuture<Result<QString>> SongLoudnessFinder::fileOf(const TrackSource& source)
{
    if (source.url.isLocalFile()) {
        return QtFuture::makeReadyValueFuture(Result<QString>(source.url.toLocalFile()));
    }
    if (!m_deps.mayFetch() || !m_folder.isValid()) {
        return failed<QString>(Failure::of(FailureKind::NotAvailable, QStringLiteral("songs are not fetched now")));
    }
    const QString part = m_folder.filePath(QStringLiteral("song.part"));
    return m_deps.downloader.download(source.url, part)
        .then(this, [this, part](const Result<QString>& extension) -> Result<QString> {
            if (!extension) {
                return extension.failure();
            }
            // The decoder goes by the name.
            const QString file = m_folder.filePath(QStringLiteral("song") + extension.value());
            QFile::remove(file);
            if (!QFile::rename(part, file)) {
                return Failure::of(FailureKind::Unknown, QStringLiteral("the fetched song could not be kept"));
            }
            return file;
        });
}

QFuture<Result<double>> SongLoudnessFinder::measureFile(const QString& filePath)
{
    const bool isTemporary = filePath.startsWith(m_folder.path());
    return QtConcurrent::run(&m_worker, [&reader = m_deps.reader, stop = m_stop.get_token(), filePath, isTemporary]() {
        Result<double> loudness = reader.measure(filePath, stop);
        if (isTemporary) {
            QFile::remove(filePath);
        }
        return loudness;
    });
}

void SongLoudnessFinder::finish(RequestScope::Token token, const QString& key, const Result<double>& loudness)
{
    if (!m_measurements.isCurrent(token)) {
        return;
    }
    if (m_tried.size() >= kMaxTried) {
        m_tried.clear();
    }
    m_tried.insert(key, loudness ? std::optional<double>(loudness.value()) : std::nullopt);
    m_isBusy = false;
    emit finished();
}

} // namespace lmp::core
