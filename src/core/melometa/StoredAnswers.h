#pragma once

#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QByteArray>
#include <QFuture>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QtGlobal>

#include <chrono>
#include <map>
#include <memory>
#include <optional>

namespace lmp::core::melometa {

// Keeps the answers of the free services on disk. A kept answer is given
// without asking the service while it is fresh, and also later when the
// service does not answer. Only for public GET requests: the address alone
// says which answer it is.
//
// The folder holds one file per answer, named by the hash of its address and
// dated when it was fetched; the oldest go first when it grows past
// its budget.
//
// Threading: used on one thread, where futures finish, exactly once; file
// work runs on a worker thread of its own. Cancelling a returned future
// cancels the request behind it. Pending futures finish as Cancelled when
// this is destroyed. The transport must outlive it.
class StoredAnswers final : public QObject, public net::IHttpTransport {
    Q_OBJECT

public:
    static constexpr std::chrono::hours Fresh{7 * 24};
    static constexpr qint64 DefaultBudgetBytes = 64LL * 1024 * 1024;

    StoredAnswers(net::IHttpTransport& transport, QString folder, qint64 budgetBytes = DefaultBudgetBytes,
                  QObject* parent = nullptr);
    ~StoredAnswers() override;

    StoredAnswers(const StoredAnswers&) = delete;
    StoredAnswers& operator=(const StoredAnswers&) = delete;

    [[nodiscard]] QFuture<Result<net::HttpResponse>> send(const net::HttpRequest& request) override;

private:
    using Outcome = Result<net::HttpResponse>;
    using RequestId = quint64;
    struct Pending;
    struct Stored {
        QByteArray body;
        bool fresh = false;
    };

    void onStored(RequestId id, const std::optional<Stored>& stored);
    void onAnswer(RequestId id, const Outcome& outcome);
    void onCancelled(RequestId id);
    void finish(RequestId id, Outcome outcome);

    [[nodiscard]] QString pathFor(const net::HttpRequest& request) const;
    // Worker thread only.
    [[nodiscard]] static std::optional<Stored> read(const QString& path);
    void write(const QString& path, const QByteArray& body);
    void trim();

    net::IHttpTransport& m_transport;
    const QString m_folder;
    const qint64 m_budget;
    std::map<RequestId, std::unique_ptr<Pending>> m_pending;
    RequestId m_lastId = 0;
    // Bytes written since the folder was last trimmed; the worker's own.
    qint64 m_writtenSinceTrim;
    QThreadPool m_worker;
};

} // namespace lmp::core::melometa
