#pragma once

#include "core/net/PublicAddress.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QHttpHeaders>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QtGlobal>

#include <chrono>

class QNetworkAccessManager;
class QNetworkReply;

namespace lmp::core::net {

// One download, read as it arrives. Its address has to pass a check before it
// is opened, and so does each one the server redirects to.
//
// One thread. Nothing is emitted from inside a call. Destroying this ends the
// download.
class CheckedDownload final : public QObject {
    Q_OBJECT

public:
    struct Options {
        // How much waits to be taken at most; 0 for any amount.
        qint64 bufferBytes = 0;
        // A download that stands still for this long has failed; 0 for never.
        std::chrono::milliseconds timeout{0};
        // Sent beside those of every request.
        QHttpHeaders headers;
    };

    // The network outlives this.
    CheckedDownload(QNetworkAccessManager& network, AddressCheck mayOpen, QObject* parent = nullptr);
    ~CheckedDownload() override;

    CheckedDownload(const CheckedDownload&) = delete;
    CheckedDownload& operator=(const CheckedDownload&) = delete;

    // Call once.
    void open(const QUrl& address, const Options& options);
    // What arrived and was not taken yet, also after the end.
    [[nodiscard]] QByteArray take();

    // Once opened: where the content really is, and what kind it is.
    [[nodiscard]] QUrl address() const;
    [[nodiscard]] QByteArray contentType() const;
    // As the server sent it; empty without one.
    [[nodiscard]] QByteArray header(QByteArrayView name) const;

signals:
    void opened();
    void arrived();
    // Once, as the last one. `failure` is for logs, and empty after a whole
    // download.
    void finished(const QString& failure);

private:
    void check(const QUrl& address, const Options& options);
    void start(const QUrl& address, const Options& options);
    void checkRedirect(const QUrl& address);
    void handleHeaders();
    void handleFinished();
    void refuse();

    QNetworkAccessManager& m_network;
    const AddressCheck m_mayOpen;
    QPointer<QNetworkReply> m_reply;
    bool m_isOpen = false;
};

} // namespace lmp::core::net
