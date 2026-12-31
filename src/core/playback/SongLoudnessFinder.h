#pragma once

#include "core/async/RequestScope.h"
#include "core/async/Result.h"
#include "core/model/Track.h"

#include <QFuture>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QThreadPool>

#include <functional>
#include <optional>
#include <stop_token>

namespace lmp::platform {
class ILoudnessReader;
} // namespace lmp::platform

namespace lmp::core {

class IStreamDownloader;
class TrackSourceResolver;
struct TrackSource;

// Finds out how loud songs are, one after another. A song that streams is
// fetched into a temporary file first, which is gone once it was measured.
// What was found is kept while the app runs, and so is that nothing was.
//
// GUI thread only; files are decoded on a worker thread.
class SongLoudnessFinder final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        TrackSourceResolver& sources;
        IStreamDownloader& downloader;
        const platform::ILoudnessReader& reader;
        // Whether songs may be fetched for this, which costs data.
        std::function<bool()> mayFetch;
    };

    // Everything in `dependencies` outlives this object.
    explicit SongLoudnessFinder(Dependencies dependencies, QObject* parent = nullptr);
    // Waits for the worker, which stops at once.
    ~SongLoudnessFinder() override;

    // In LUFS; nothing for a song that was not, or could not be, measured.
    [[nodiscard]] std::optional<double> loudnessOf(const Track& track) const;
    // Measures the first of `songs` that was not tried yet. Nothing happens
    // while another one is being measured.
    void findFirstOf(const QList<Track>& songs);

signals:
    // A song was measured, or could not be.
    void finished();

private:
    [[nodiscard]] bool isWanted(const Track& track) const;
    [[nodiscard]] QFuture<Result<QString>> fileOf(const TrackSource& source);
    [[nodiscard]] QFuture<Result<double>> measureFile(const QString& filePath);
    void finish(RequestScope::Token token, const QString& key, const Result<double>& loudness);

    Dependencies m_deps;
    QTemporaryDir m_folder;
    // By source key; nothing for one that could not be measured.
    QHash<QString, std::optional<double>> m_tried;
    RequestScope m_measurements;
    bool m_isBusy = false;
    std::stop_source m_stop;
    QThreadPool m_worker;
};

} // namespace lmp::core
