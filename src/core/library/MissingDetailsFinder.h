#pragma once

#include "core/async/Result.h"
#include "core/library/AlbumLookup.h"

#include <QByteArray>
#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QtGlobal>

#include <chrono>
#include <functional>

namespace lmp::core::db {
class FoundDetailsRepository;
}

namespace lmp::core {

class ArtworkCache;
class UserDataOperationGate;

// Finds covers and album names online for music files that lack them, one
// album at a time in the background. What it finds is kept in the library and
// the covers folder, so it also shows without a network; the music files are
// never written to.
//
// An album that isn't found is looked up again after AskAgainAfter. When the
// services stop answering, the rest waits for RetryAfter.
//
// GUI thread only; pictures are written on a worker of its own.
class MissingDetailsFinder final : public QObject {
    Q_OBJECT

public:
    static constexpr std::chrono::days AskAgainAfter{30};
    static constexpr std::chrono::minutes RetryAfter{15};
    // Lookups that fail in a row before the rest waits.
    static constexpr int MaxFailures = 3;
    // `changed` comes at most this often, since views read the library again.
    static constexpr std::chrono::milliseconds ChangeInterval{std::chrono::seconds(4)};

    struct Dependencies {
        db::FoundDetailsRepository& details;
        const ArtworkCache& covers;
        UserDataOperationGate& gate;
        // Fails with NotFound when no album is certain.
        std::function<QFuture<Result<FoundAlbum>>(const AlbumLookup&)> findAlbum;
        std::function<QFuture<Result<QByteArray>>(const QString& address)> fetchPicture;
        // Whether anything may be looked up now.
        std::function<bool()> allowed;
    };

    // Every dependency must outlive this object.
    explicit MissingDetailsFinder(Dependencies dependencies, QObject* parent = nullptr);
    // Waits for a picture that is being written.
    ~MissingDetailsFinder() override;

    MissingDetailsFinder(const MissingDetailsFinder&) = delete;
    MissingDetailsFinder& operator=(const MissingDetailsFinder&) = delete;

    // Starts on what is incomplete now, or stops when that isn't allowed any
    // more. To be called whenever either may have changed.
    void update();

    [[nodiscard]] bool isRunning() const { return m_running; }

signals:
    // Covers or album names were added to the library.
    void changed();

private:
    void start();
    void stop();
    void lookUpNext();
    void onAlbum(const AlbumLookup& lookup, const Result<FoundAlbum>& album);
    void onPicture(const AlbumLookup& lookup, const FoundAlbum& album, const Result<QByteArray>& picture);
    void save(const AlbumLookup& lookup, const QString& albumTitle, const QString& coverAddress);
    void onFailure();
    void continueSoon();

    // Calls `then` with the future's value unless this run was stopped.
    template <typename Value, typename Then>
    void whenDone(QFuture<Value> future, Then then);

    Dependencies m_deps;
    QThreadPool m_worker;
    QTimer m_retry;
    QTimer m_announce;
    QList<AlbumLookup> m_waiting;
    // Tells the answers of this run from those of one that was stopped.
    quint64 m_run = 0;
    int m_failures = 0;
    bool m_running = false;
    // There is more to look up than when the list was read.
    bool m_readAgain = false;
};

} // namespace lmp::core
