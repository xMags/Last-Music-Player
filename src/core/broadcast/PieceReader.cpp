#include "core/broadcast/PieceReader.h"

#include "core/broadcast/PieceSound.h"
#include "core/net/CheckedDownload.h"

#include <QNetworkAccessManager>

#include <algorithm>
#include <memory>
#include <utility>

namespace lmp::core::broadcast {

namespace {

using namespace std::chrono_literals;

constexpr qint64 MostPlaylistBytes = 2 * 1024 * 1024;
constexpr qint64 MostPieceBytes = 16 * 1024 * 1024;
constexpr std::chrono::milliseconds FetchTimeout = 20s;

constexpr std::chrono::milliseconds ShortestWait = 1s;
// Without a new piece for this long, no more are coming.
constexpr std::chrono::milliseconds LongestSilence = 60s;
// One missing piece is a short gap; several mean that something is wrong.
constexpr int MostLostPieces = 3;

} // namespace

PieceReader::PieceReader(QNetworkAccessManager& network, net::AddressCheck mayOpen, QObject* parent)
    : QObject(parent)
    , m_network(network)
    , m_mayOpen(std::move(mayOpen))
{
    m_wait.setSingleShot(true);
    connect(&m_wait, &QTimer::timeout, this, [this]() { fetch(m_address, MostPlaylistBytes, &PieceReader::follow); });
}

void PieceReader::start(const QUrl& address, const QByteArray& playlist)
{
    m_address = address;
    if (const std::optional<QUrl> version = bestVersionIn(playlist, address)) {
        m_address = *version;
        fetch(m_address, MostPlaylistBytes, &PieceReader::begin);
        return;
    }
    QMetaObject::invokeMethod(
        this, [this, address, playlist]() { begin({.content = playlist, .address = address, .failure = {}}); },
        Qt::QueuedConnection);
}

QByteArray PieceReader::take()
{
    QByteArray sound = std::exchange(m_sound, {});
    if (!sound.isEmpty()) {
        QMetaObject::invokeMethod(this, &PieceReader::goOn, Qt::QueuedConnection);
    }
    return sound;
}

void PieceReader::fetch(const QUrl& address, qint64 mostBytes, Handler handler)
{
    m_isFetching = true;
    auto* download = new net::CheckedDownload(m_network, m_mayOpen, this);
    const auto content = std::make_shared<QByteArray>();
    const auto answer = [this, download, content, handler](const QString& failure) {
        // It may be the one calling.
        download->disconnect(this);
        download->deleteLater();
        m_isFetching = false;
        (this->*handler)({.content = *content, .address = download->address(), .failure = failure});
    };
    connect(download, &net::CheckedDownload::arrived, this, [download, content, mostBytes, answer]() {
        *content += download->take();
        if (content->size() > mostBytes) {
            answer(QStringLiteral("the station sent too much at once"));
        }
    });
    connect(download, &net::CheckedDownload::finished, this, [download, content, answer](const QString& failure) {
        *content += download->take();
        answer(failure);
    });
    download->open(address, {.bufferBytes = 0, .timeout = FetchTimeout});
}

void PieceReader::goOn()
{
    if (m_hasFinished || m_isFetching || m_wait.isActive() || !m_sound.isEmpty()) {
        return;
    }
    if (m_waiting.isEmpty()) {
        waitForMore();
        return;
    }
    const PlaylistPiece piece = m_waiting.takeFirst();
    m_nextNumber = piece.number + 1;
    fetch(piece.address, MostPieceBytes, &PieceReader::takePiece);
}

// The list is asked for again no sooner than a new piece can be in it.
void PieceReader::waitForMore()
{
    if (m_hasLastPiece) {
        finish(BroadcastEnding::Ended, {});
        return;
    }
    if (m_sinceNews.durationElapsed() > LongestSilence + pieceLength()) {
        finish(BroadcastEnding::Failed, QStringLiteral("the station stopped sending"));
        return;
    }
    const auto sinceAsked = std::chrono::duration_cast<std::chrono::milliseconds>(m_sinceAsked.durationElapsed());
    m_wait.start(std::max(std::max(pieceLength() / 2, ShortestWait) - sinceAsked, std::chrono::milliseconds(0)));
}

void PieceReader::begin(const Fetched& playlist)
{
    if (!playlist.failure.isEmpty()) {
        finish(BroadcastEnding::Failed, playlist.failure);
        return;
    }
    const std::optional<PiecePlaylist> parsed = parsePiecePlaylist(playlist.content, playlist.address);
    if (!parsed) {
        finish(BroadcastEnding::NotUnderstood, QStringLiteral("the station's playlist can't be joined"));
        return;
    }
    note(*parsed);
    m_sinceAsked.start();
    m_waiting = piecesToStartWith(*parsed);
    goOn();
}

void PieceReader::follow(const Fetched& playlist)
{
    m_sinceAsked.start();
    if (!playlist.failure.isEmpty()) {
        goOn(); // it may answer the next time
        return;
    }
    const std::optional<PiecePlaylist> parsed = parsePiecePlaylist(playlist.content, playlist.address);
    if (!parsed) {
        finish(BroadcastEnding::Failed, QStringLiteral("the station's playlist can't be joined any more"));
        return;
    }
    m_hasLastPiece = parsed->hasEnded;
    m_waiting = piecesFrom(*parsed, m_nextNumber);
    if (!m_waiting.isEmpty()) {
        note(*parsed);
    }
    goOn();
}

void PieceReader::takePiece(const Fetched& piece)
{
    m_sound = piece.failure.isEmpty() ? soundInPiece(piece.content) : QByteArray();
    if (!m_sound.isEmpty()) {
        m_lostPieces = 0;
        m_heardSound = true;
        emit arrived();
        return;
    }
    if (++m_lostPieces < MostLostPieces) {
        goOn();
        return;
    }
    const bool isReachable = piece.failure.isEmpty();
    finish(isReachable && !m_heardSound ? BroadcastEnding::NotUnderstood : BroadcastEnding::Failed,
           isReachable ? QStringLiteral("there is no sound in the station's files") : piece.failure);
}

void PieceReader::note(const PiecePlaylist& playlist)
{
    m_pieceSeconds = playlist.pieceSeconds;
    m_hasLastPiece = playlist.hasEnded;
    m_sinceNews.start();
}

void PieceReader::finish(BroadcastEnding ending, const QString& detail)
{
    m_hasFinished = true;
    emit finished(ending, detail);
}

std::chrono::milliseconds PieceReader::pieceLength() const
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::duration<double>(m_pieceSeconds));
}

} // namespace lmp::core::broadcast
