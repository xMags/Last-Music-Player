#pragma once

#include "core/broadcast/BroadcastEnding.h"
#include "core/net/CheckedDownload.h"
#include "core/net/PublicAddress.h"

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

#include <memory>

namespace lmp::core::broadcast {

class PieceReader;

// Reads a live station as one stream of sound, whether it sends one file
// without an end or many small ones.
//
// One thread. Nothing is emitted from inside a call. Destroying this hangs up.
class BroadcastReader final : public QObject {
    Q_OBJECT

public:
    // `mayOpen` is asked about every address this leads to.
    BroadcastReader(const QUrl& address, net::AddressCheck mayOpen, QObject* parent = nullptr);
    ~BroadcastReader() override;

    BroadcastReader(const BroadcastReader&) = delete;
    BroadcastReader& operator=(const BroadcastReader&) = delete;

    // What arrived and was not taken yet, also after the end. While nothing is
    // taken, little more is fetched.
    [[nodiscard]] QByteArray take();

signals:
    void arrived();
    // Once, as the last one. `detail` is for logs.
    void finished(lmp::core::broadcast::BroadcastEnding ending, const QString& detail);

private:
    void handleArrived();
    void handleFinished(const QString& failure);
    void readPieces();

    QNetworkAccessManager m_network;
    const net::AddressCheck m_mayOpen;
    net::CheckedDownload m_stream;
    bool m_isPlaylist = false;
    QByteArray m_playlist;
    std::unique_ptr<PieceReader> m_pieces;
};

} // namespace lmp::core::broadcast
