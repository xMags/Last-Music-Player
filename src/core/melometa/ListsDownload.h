#pragma once

#include "core/async/Result.h"
#include "core/melometa/InstalledLists.h"
#include "core/melometa/ListsIndex.h"
#include "core/net/HttpMessage.h"

#include <QByteArray>
#include <QFuture>
#include <QHash>
#include <QObject>
#include <QPromise>
#include <QSet>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <QtGlobal>

#include <chrono>
#include <functional>
#include <memory>
#include <vector>

namespace lmp::core {
class PlaybackClock;
class PlaybackTimer;
class UserDataOperationGate;
} // namespace lmp::core

namespace lmp::core::net {
class IHttpTransport;
}

namespace lmp::core::melometa {

// Keeps Melometa's lists on this PC up to date with the ones published: the
// day's lists, those of the country Home shows and of the countries the user
// opens, and the song list. The host's index says what there is; only files
// that differ from those here are downloaded, and each is checked before it
// replaces the old one (InstalledLists).
//
// The index is asked for when Melometa comes into use and every RenewAfter
// from then on; after a failure, sooner at first and then less and less often.
//
// GUI thread only; files are read and written on a worker of its own.
class ListsDownload final : public QObject {
    Q_OBJECT

public:
    static constexpr std::chrono::milliseconds RenewAfter{std::chrono::hours(6)};
    static constexpr std::chrono::milliseconds FirstRetryAfter{std::chrono::minutes(1)};
    // Each failure in a row makes the wait this many times longer.
    static constexpr int RetryGrowth = 3;
    static constexpr std::chrono::milliseconds LongestRetryAfter{std::chrono::hours(6)};

    struct Dependencies {
        net::IHttpTransport& transport;
        PlaybackClock& clock;
        UserDataOperationGate& gate;
        // Names the app to the host.
        QByteArray userAgent;
        // Where the lists are (listsAddress); while empty nothing is asked.
        QUrl address;
        InstalledLists::Paths paths;
        // Melometa is in use.
        std::function<bool()> allowed;
        std::function<bool()> online;
        // The connection costs money per byte: the song list waits.
        std::function<bool()> metered;
        // As HomeCountry::wanted.
        std::function<QString()> homeCountry;
    };

    // Every dependency must outlive this object.
    explicit ListsDownload(Dependencies dependencies, QObject* parent = nullptr);
    // Waits for a file that is being written.
    ~ListsDownload() override;

    ListsDownload(const ListsDownload&) = delete;
    ListsDownload& operator=(const ListsDownload&) = delete;

    // Starts, goes on or stops, as things are now. To be called whenever the
    // music source, the connection or Home's country may have changed.
    void update();

    // Brings one country's lists. Finishes once they are here, or cannot be
    // had now; at once when there is nothing to bring.
    [[nodiscard]] QFuture<void> fetchCountry(const QString& code);

    // Whether what Home shows may be replaced soon: the index is being asked
    // for, or one of Home's lists is on its way.
    [[nodiscard]] bool isBringingHomeLists() const;

    // Stops and deletes every list on this PC; update() starts over. False
    // when a file could not be deleted.
    [[nodiscard]] bool removeAll();

signals:
    // isBringingHomeLists() is another.
    void bringingHomeListsChanged();
    // What Home shows was replaced, all of it that is new.
    void homeListsChanged();
    // The lists of a country the user opened were replaced.
    void countryListsChanged();
    void songListChanged();

private:
    using Answer = Result<net::HttpResponse>;

    // A published file and where it belongs on this PC.
    struct Wanted {
        QString path;
        ListsIndex::File file;
    };
    // Somebody waits for the country file at `path`.
    struct Waiting {
        QString path;
        QPromise<void> promise;
    };

    void stop();
    void checkInstalled();
    void askForIndex();
    void onIndex(const Answer& answer);
    void fetchMissing();
    [[nodiscard]] QList<Wanted> wantedFiles() const;
    void fetch(const Wanted& wanted);
    void onFile(const Wanted& wanted, const Answer& answer);
    void onInstalled(const Wanted& wanted, const Result<void>& installed);
    void onFileFailed(const Wanted& wanted, const Failure& failure);
    void cancelSongList();
    void retryLater();
    void forgetFailuresWhenDone();
    void announce(const QString& path);
    void announceHomeLists();
    // Tells of isBringingHomeLists() when it became another.
    void followHomeLists();
    void finishWaiting();

    [[nodiscard]] QString countryPath(const QString& code) const;
    [[nodiscard]] bool isHomeList(const QString& path) const;
    [[nodiscard]] bool isHomeListUnderway() const;
    [[nodiscard]] QFuture<Answer> send(const QString& path, qint64 maxBytes, std::chrono::milliseconds timeout);

    // Calls `then` with the future's value unless this was stopped meanwhile.
    template <typename Value, typename Then>
    void whenDone(QFuture<Value> future, Then then);

    const Dependencies m_deps;
    // The worker's; the GUI thread uses it only while the worker rests.
    InstalledLists m_files;
    std::unique_ptr<PlaybackTimer> m_nextIndex;
    QFuture<Answer> m_indexAnswer;
    // Files on their way or being installed, by path on this PC.
    QHash<QString, QFuture<Answer>> m_active;
    // Files this index named that could not be had; the next one may.
    QSet<QString> m_failed;
    // The checksums of the lists on this PC, by path.
    QHash<QString, QByteArray> m_installed;
    ListsIndex m_index;
    // The countries the user opened.
    QSet<QString> m_opened;
    std::vector<Waiting> m_waiting;
    // Tells what was asked before a stop from what was asked after it.
    quint64 m_run = 0;
    int m_failures = 0;
    bool m_inUse = false;
    bool m_asking = false;
    bool m_hasIndex = false;
    bool m_homeListsNew = false;
    // isBringingHomeLists() as last told.
    bool m_toldOfHomeLists = false;
    // Last, so that its work is over before the rest goes.
    QThreadPool m_worker;
};

} // namespace lmp::core::melometa
