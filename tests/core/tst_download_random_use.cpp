#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QObject>
#include <QPromise>
#include <QSet>
#include <QTemporaryDir>
#include <QTest>

#include <deque>
#include <memory>
#include <optional>
#include <random>

#include "core/downloads/DownloadManager.h"
#include "core/settings/SettingsStore.h"

using lmp::core::DownloadItem;
using lmp::core::DownloadItemState;
using lmp::core::DownloadJobSummary;
using lmp::core::DownloadManager;
using lmp::core::DownloadTrackRequest;
using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::IDownloadFetcher;
using lmp::core::Result;

namespace {

constexpr int SessionCount = 15;
constexpr int StepsPerSession = 60;
constexpr int SongCount = 7;
constexpr qsizetype PieceSize = 4;
const QString Scope = QStringLiteral("download|Account:owner-a\n");

void settle()
{
    for (int round = 0; round < 4; ++round) {
        QCoreApplication::processEvents();
    }
}

// Sends songs piece by piece. A song's file can change on the server, which
// is when a resumed download must start over.
class PieceServer final : public IDownloadFetcher {
public:
    QFuture<Result<Outcome>> fetch(const QUrl& url, const QString& filePath, std::uint64_t offset,
                                   const QString& ifRange, Stop stop, Progress progress, Validated validated) override
    {
        const QString title = url.path().mid(1);
        const bool isSameFile = ifRange == validatorOf(title);
        Transfer transfer{.title = title,
                          .path = filePath,
                          .content = contentOf(title),
                          .written = isSameFile ? static_cast<qsizetype>(offset) : 0,
                          .isAppended = isSameFile && offset > 0,
                          .stop = std::move(stop),
                          .progress = std::move(progress),
                          .promise = std::make_shared<QPromise<Result<Outcome>>>()};
        validated(validatorOf(title));
        transfer.promise->start();
        QFuture<Result<Outcome>> future = transfer.promise->future();
        m_transfers.push_back(std::move(transfer));
        ++m_started;
        return future;
    }

    enum class Fault { None, Refused, ConnectionLost };

    // Moves one transfer on. False when none is under way.
    bool work(int which, Fault fault)
    {
        if (m_transfers.empty()) {
            return false;
        }
        const auto chosen = m_transfers.begin() + which % static_cast<int>(m_transfers.size());
        if (chosen->stop()) {
            end(chosen, Outcome{.stopped = true, .appended = chosen->isAppended, .mediaType = {}});
            return true;
        }
        if (fault != Fault::None) {
            const bool isRefused = fault == Fault::Refused;
            end(chosen, Failure::of(isRefused ? FailureKind::Server : FailureKind::Network,
                                    QStringLiteral("interrupted"), isRefused ? 503 : 0));
            return true;
        }
        writePiece(*chosen);
        if (chosen->written >= chosen->content.size()) {
            end(chosen, Outcome{.stopped = false, .appended = chosen->isAppended, .mediaType = QStringLiteral("audio/mpeg")});
        }
        return true;
    }

    // The app is gone, and its connections with it.
    void dropAll() { m_transfers.clear(); }
    void changeFile(const QString& title) { ++m_versions[title]; }

    [[nodiscard]] bool isACompleteFile(const QString& title, const QByteArray& bytes) const
    {
        for (int version = 0; version <= m_versions.value(title); ++version) {
            if (bytes == contentOf(title, version)) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] int started() const { return m_started; }

private:
    struct Transfer {
        QString title;
        QString path;
        QByteArray content;
        qsizetype written = 0;
        bool isAppended = false;
        Stop stop;
        Progress progress;
        std::shared_ptr<QPromise<Result<Outcome>>> promise;
    };

    [[nodiscard]] static QByteArray contentOf(const QString& title, int version)
    {
        return (title + QString::number(version) + u'.').toLatin1().repeated(4);
    }
    [[nodiscard]] QByteArray contentOf(const QString& title) const { return contentOf(title, m_versions.value(title)); }
    [[nodiscard]] QString validatorOf(const QString& title) const
    {
        return QStringLiteral("\"%1-%2\"").arg(title).arg(m_versions.value(title));
    }

    static void writePiece(Transfer& transfer)
    {
        QFile file(transfer.path);
        const bool isFirst = transfer.written == 0;
        if (!file.open(QIODevice::WriteOnly | (isFirst ? QIODevice::Truncate : QIODevice::Append))) {
            return;
        }
        file.write(transfer.content.mid(transfer.written, PieceSize));
        transfer.written += PieceSize;
        transfer.progress(static_cast<std::uint64_t>(transfer.written),
                          static_cast<std::uint64_t>(transfer.content.size()));
    }

    void end(std::deque<Transfer>::iterator transfer, Result<Outcome> outcome)
    {
        const std::shared_ptr<QPromise<Result<Outcome>>> promise = transfer->promise;
        m_transfers.erase(transfer);
        promise->addResult(std::move(outcome));
        promise->finish();
    }

    std::deque<Transfer> m_transfers;
    QHash<QString, int> m_versions;
    int m_started = 0;
};

// One listener using the downloads page at random over a bad connection.
class RandomDownloader {
public:
    explicit RandomDownloader(std::uint32_t seed)
        : m_random(seed)
        , m_settings(m_folder.filePath(QStringLiteral("Settings.json")))
    {
        openApp();
    }

    [[nodiscard]] QString step()
    {
        const int startedBefore = m_server.started();
        const bool wasPaused = m_manager->snapshot().allPaused;
        m_presses.append(pressSomething());
        settle();
        if (wasPaused && m_manager->snapshot().allPaused && m_server.started() != startedBefore) {
            return QStringLiteral("a download started while all are paused");
        }
        return checkList();
    }

    // With a good connection every wanted song arrives, and nothing else stays.
    [[nodiscard]] QString finish()
    {
        m_playing.reset();
        m_manager->resumeAll();
        for (int round = 0; round < 2000; ++round) {
            for (const DownloadJobSummary& job : m_manager->snapshot().jobs) {
                m_manager->retryJob(job.job.id);
            }
            settle();
            if (!m_server.work(0, PieceServer::Fault::None)) {
                break;
            }
            settle();
        }
        if (m_manager->running() != 0) {
            return QStringLiteral("counts a transfer that is over");
        }
        if (const QString problem = checkList(); !problem.isEmpty()) {
            return problem;
        }
        return checkFiles();
    }

    [[nodiscard]] QString presses() const { return m_presses.join(u' '); }

private:
    void openApp()
    {
        m_manager.emplace(DownloadManager::Dependencies{
            .settings = m_settings,
            .gate = m_gate,
            .fetcher = m_server,
            .stateFile = m_folder.filePath(QStringLiteral("Downloads.json")),
            .defaultFolder = m_folder.filePath(QStringLiteral("Offline")),
            .resolve =
                [](const DownloadItem& item) {
                    return QtFuture::makeReadyValueFuture(
                        Result<QUrl>(QUrl(QStringLiteral("https://stream.example.test/") + item.title)));
                },
            .scopePrefix = [] { return Scope; },
            .metered = [] { return false; },
            .onBattery = [] { return false; }});
        m_manager->initialize();
        settle();
    }

    [[nodiscard]] int pick(int count) { return std::uniform_int_distribution<int>(0, count - 1)(m_random); }
    [[nodiscard]] QString someTitle() { return QStringLiteral("song%1").arg(pick(SongCount)); }

    [[nodiscard]] static DownloadTrackRequest requestFor(const QString& title)
    {
        DownloadTrackRequest request;
        request.stableKey = Scope + title;
        request.sourceUrl = QStringLiteral("https://music.example.test/") + title;
        request.title = title;
        return request;
    }

    [[nodiscard]] std::optional<lmp::core::DownloadJob> someJob()
    {
        const QList<DownloadJobSummary> jobs = m_manager->snapshot().jobs;
        if (jobs.isEmpty()) {
            return std::nullopt;
        }
        return jobs.at(pick(static_cast<int>(jobs.size()))).job;
    }

    QString pressSomething()
    {
        switch (pick(20)) {
        case 0:
        case 1:
        case 2:
            return download();
        case 3:
            m_manager->pauseAll();
            return QStringLiteral("pause-all");
        case 4:
            m_manager->resumeAll();
            return QStringLiteral("resume-all");
        case 5:
            return pressJob();
        case 6:
            return pressSong();
        case 7:
            return pressOutsideTheApp();
        case 8:
            if (pick(2) == 0) {
                return restart();
            }
            return QStringLiteral("nothing");
        case 9:
            m_manager->clearCompletedHistory();
            return QStringLiteral("clear-completed");
        default:
            break;
        }
        PieceServer::Fault fault = PieceServer::Fault::None;
        if (pick(8) == 0) {
            fault = pick(2) == 0 ? PieceServer::Fault::Refused : PieceServer::Fault::ConnectionLost;
        }
        (void)m_server.work(pick(2), fault);
        return fault == PieceServer::Fault::None ? QStringLiteral("piece") : QStringLiteral("fails");
    }

    QString download()
    {
        QList<DownloadTrackRequest> requests;
        QStringList titles;
        for (int count = 1 + pick(4); count > 0; --count) {
            const QString title = someTitle();
            titles.append(title);
            requests.append(requestFor(title));
            m_wanted.insert(title);
        }
        (void)m_manager->enqueue(QStringLiteral("Album"), {}, {}, requests);
        return QStringLiteral("download-") + titles.join(u'+');
    }

    QString pressJob()
    {
        const std::optional<lmp::core::DownloadJob> job = someJob();
        if (!job) {
            return QStringLiteral("nothing");
        }
        switch (pick(3)) {
        case 0:
            m_manager->pauseJob(job->id);
            return QStringLiteral("pause-job");
        case 1:
            m_manager->resumeJob(job->id);
            return QStringLiteral("resume-job");
        default:
            m_manager->retryJob(job->id);
            return QStringLiteral("retry-job");
        }
    }

    QString pressSong()
    {
        const QString title = someTitle();
        switch (pick(4)) {
        case 0: {
            const std::optional<lmp::core::DownloadJob> job = someJob();
            if (!job) {
                return QStringLiteral("nothing");
            }
            const DownloadItem item = job->items.at(pick(static_cast<int>(job->items.size())));
            m_manager->cancelItem(job->id, item.id);
            if (item.state != DownloadItemState::Completed) {
                m_wanted.remove(item.title);
            }
            return QStringLiteral("cancel-") + item.title;
        }
        case 1:
            if (pick(6) == 0) {
                if (m_manager->removeAllDownloads()) {
                    m_wanted.clear();
                } else {
                    m_wanted = finishedTitles();
                }
                return QStringLiteral("remove-all");
            }
            m_manager->retrySong(Scope + title);
            return QStringLiteral("retry-") + title;
        default:
            if (m_manager->removeSong(Scope + title)) {
                m_wanted.remove(title);
            }
            return QStringLiteral("remove-") + title;
        }
    }

    QString pressOutsideTheApp()
    {
        const QList<DownloadItem> finished = m_manager->finishedSongs();
        switch (pick(4)) {
        case 0:
            m_server.changeFile(someTitle());
            return QStringLiteral("file-changes");
        case 1:
            if (!m_playing && !finished.isEmpty()) {
                // An open file cannot be deleted.
                m_playing = std::make_unique<QFile>(finished.first().filePath);
                (void)m_playing->open(QIODevice::ReadOnly);
                return QStringLiteral("play-") + finished.first().title;
            }
            m_playing.reset();
            return QStringLiteral("stop-playing");
        case 2:
            if (!finished.isEmpty() && !m_playing) {
                (void)QFile::remove(finished.last().filePath);
                m_hasLostFiles = true;
                return QStringLiteral("file-lost-") + finished.last().title;
            }
            return QStringLiteral("nothing");
        default:
            return QStringLiteral("nothing");
        }
    }

    QString restart()
    {
        const bool isClean = pick(3) != 0;
        if (isClean) {
            m_manager->shutdown();
        }
        m_manager.reset();
        m_server.dropAll();
        settle();
        openApp();
        return isClean ? QStringLiteral("restart") : QStringLiteral("crash");
    }

    [[nodiscard]] QSet<QString> finishedTitles() const
    {
        QSet<QString> titles;
        for (const DownloadItem& item : m_manager->finishedSongs()) {
            titles.insert(item.title);
        }
        return titles;
    }

    [[nodiscard]] QString checkList() const
    {
        if (m_manager->running() > DownloadManager::MaxConcurrentTransfers) {
            return QStringLiteral("more than two transfers at once");
        }
        QSet<QString> listed;
        for (const DownloadJobSummary& job : m_manager->snapshot().jobs) {
            for (const DownloadItem& item : job.job.items) {
                if (listed.contains(item.title)) {
                    return QStringLiteral("a song is listed twice; ") + item.title;
                }
                listed.insert(item.title);
            }
        }
        listed.unite(finishedTitles());
        if (listed != m_wanted) {
            const QSet<QString> lost = m_wanted - listed;
            return lost.isEmpty() ? QStringLiteral("a song given up is still listed; ") + describe(listed - m_wanted)
                                  : QStringLiteral("a song left the list by itself; ") + describe(lost);
        }
        return {};
    }

    [[nodiscard]] static QString describe(const QSet<QString>& titles)
    {
        return QStringList(titles.cbegin(), titles.cend()).join(u',');
    }

    [[nodiscard]] QString checkFiles() const
    {
        QSet<QString> known;
        for (const DownloadItem& item : m_manager->finishedSongs()) {
            QFile file(item.filePath);
            // A file deleted elsewhere comes back at the next start.
            if (!file.exists() && m_hasLostFiles) {
                continue;
            }
            if (!file.open(QIODevice::ReadOnly) || !m_server.isACompleteFile(item.title, file.readAll())) {
                return QStringLiteral("a finished file is not the whole song; ") + item.title;
            }
            known.insert(QDir::cleanPath(item.filePath));
        }
        if (finishedTitles() != m_wanted) {
            return QStringLiteral("a wanted song never arrived; ") + describe(m_wanted - finishedTitles());
        }
        const QDir folder(m_folder.filePath(QStringLiteral("Offline")));
        for (const QFileInfo& file : folder.entryInfoList(QDir::Files | QDir::Hidden)) {
            if (!known.contains(QDir::cleanPath(file.absoluteFilePath()))) {
                return QStringLiteral("a file nobody knows is left behind; ") + file.fileName();
            }
        }
        return {};
    }

    std::mt19937 m_random;
    QTemporaryDir m_folder;
    lmp::core::SettingsStore m_settings;
    lmp::core::UserDataOperationGate m_gate;
    PieceServer m_server;
    std::optional<DownloadManager> m_manager;
    std::unique_ptr<QFile> m_playing;
    QSet<QString> m_wanted;
    bool m_hasLostFiles = false;
    QStringList m_presses;
};

} // namespace

// The downloads under many random presses, a bad connection and restarts.
class DownloadRandomUseTest : public QObject {
    Q_OBJECT

private slots:
    void anyOrderOfPressesKeepsWhatWasWanted();
};

void DownloadRandomUseTest::anyOrderOfPressesKeepsWhatWasWanted()
{
    QHash<QString, int> problems;
    for (int session = 0; session < SessionCount; ++session) {
        RandomDownloader downloader(static_cast<std::uint32_t>(session));
        QString problem;
        for (int step = 0; step < StepsPerSession && problem.isEmpty(); ++step) {
            problem = downloader.step();
        }
        if (problem.isEmpty()) {
            problem = downloader.finish();
        }
        if (!problem.isEmpty() && ++problems[problem.section(u';', 0, 0)] <= 2) {
            qWarning("session %d: %s\n  after %s", session, qPrintable(problem), qPrintable(downloader.presses()));
        }
    }
    for (auto problem = problems.cbegin(); problem != problems.cend(); ++problem) {
        qWarning("%d sessions: %s", problem.value(), qPrintable(problem.key()));
    }
    QVERIFY(problems.isEmpty());
}

QTEST_GUILESS_MAIN(DownloadRandomUseTest)
#include "tst_download_random_use.moc"
