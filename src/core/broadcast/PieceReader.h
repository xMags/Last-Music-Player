#pragma once

#include "core/broadcast/BroadcastEnding.h"
#include "core/broadcast/PiecePlaylist.h"
#include "core/net/PublicAddress.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QtGlobal>

#include <chrono>

class QNetworkAccessManager;

namespace lmp::core::broadcast {

// Joins a broadcast that is sent in many small files into one stream of sound.
//
// One thread. Nothing is emitted from inside a call.
class PieceReader final : public QObject {
    Q_OBJECT

public:
    // The network outlives this.
    PieceReader(QNetworkAccessManager& network, net::AddressCheck mayOpen, QObject* parent = nullptr);

    // Call once. `playlist` is what `address` answered.
    void start(const QUrl& address, const QByteArray& playlist);
    // The sound of the next piece. The one after it is fetched once this one
    // was taken.
    [[nodiscard]] QByteArray take();

signals:
    void arrived();
    // Once, as the last one. `detail` is for logs.
    void finished(lmp::core::broadcast::BroadcastEnding ending, const QString& detail);

private:
    struct Fetched {
        QByteArray content;
        // Where it came from in the end; what it names is relative to that.
        QUrl address;
        // Empty when it came.
        QString failure;
    };
    using Handler = void (PieceReader::*)(const Fetched&);

    void fetch(const QUrl& address, qint64 mostBytes, Handler handler);
    // Fetches the next piece, or waits for the station to name one.
    void goOn();
    void waitForMore();
    void begin(const Fetched& playlist);
    void follow(const Fetched& playlist);
    void takePiece(const Fetched& piece);
    void note(const PiecePlaylist& playlist);
    void finish(BroadcastEnding ending, const QString& detail);
    [[nodiscard]] std::chrono::milliseconds pieceLength() const;

    QNetworkAccessManager& m_network;
    const net::AddressCheck m_mayOpen;
    QUrl m_address;
    QTimer m_wait;
    QElapsedTimer m_sinceAsked;
    QElapsedTimer m_sinceNews;

    QList<PlaylistPiece> m_waiting;
    qint64 m_nextNumber = 0;
    double m_pieceSeconds = 0.0;
    int m_lostPieces = 0;
    QByteArray m_sound;
    bool m_isFetching = false;
    bool m_heardSound = false;
    // The station said that no more pieces come.
    bool m_hasLastPiece = false;
    bool m_hasFinished = false;
};

} // namespace lmp::core::broadcast
