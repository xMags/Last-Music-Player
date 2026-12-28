#include "core/broadcast/BroadcastReader.h"

#include "core/broadcast/PiecePlaylist.h"
#include "core/broadcast/PieceReader.h"

#include <utility>

namespace lmp::core::broadcast {

namespace {

constexpr qint64 BufferBytes = 256 * 1024;
constexpr qsizetype MostPlaylistBytes = 2 * 1024 * 1024;

// Asks for song titles in the sound. The answer says how far apart they stand.
[[nodiscard]] QHttpHeaders askingForSongTitles()
{
    QHttpHeaders headers;
    headers.append("Icy-MetaData", "1");
    return headers;
}

} // namespace

BroadcastReader::BroadcastReader(const QUrl& address, net::AddressCheck mayOpen, QObject* parent)
    : QObject(parent)
    , m_mayOpen(std::move(mayOpen))
    , m_stream(m_network, m_mayOpen)
{
    connect(&m_stream, &net::CheckedDownload::opened, this, &BroadcastReader::handleOpened);
    connect(&m_stream, &net::CheckedDownload::arrived, this, &BroadcastReader::handleArrived);
    connect(&m_stream, &net::CheckedDownload::finished, this, &BroadcastReader::handleFinished);
    m_stream.open(address, {.bufferBytes = BufferBytes, .timeout = {}, .headers = askingForSongTitles()});
}

BroadcastReader::~BroadcastReader() = default;

QByteArray BroadcastReader::take()
{
    if (m_pieces) {
        return m_pieces->take();
    }
    return m_isPlaylist ? QByteArray() : m_songTitles.split(m_stream.take());
}

void BroadcastReader::handleOpened()
{
    m_isPlaylist = isPiecePlaylist(m_stream.contentType(), m_stream.address());
    m_songTitles = SongTitleSplitter(m_stream.header("icy-metaint").toLongLong());
}

void BroadcastReader::handleArrived()
{
    if (!m_isPlaylist) {
        emit arrived();
        return;
    }
    m_playlist += m_stream.take();
    if (m_playlist.size() > MostPlaylistBytes) {
        m_stream.disconnect(this);
        emit finished(BroadcastEnding::NotUnderstood, QStringLiteral("the station's playlist is too long"));
    }
}

void BroadcastReader::handleFinished(const QString& failure)
{
    if (!failure.isEmpty()) {
        emit finished(BroadcastEnding::Failed, failure);
    } else if (m_isPlaylist) {
        readPieces();
    } else {
        emit finished(BroadcastEnding::Ended, {});
    }
}

void BroadcastReader::readPieces()
{
    m_playlist += m_stream.take();
    m_pieces = std::make_unique<PieceReader>(m_network, m_mayOpen);
    connect(m_pieces.get(), &PieceReader::arrived, this, &BroadcastReader::arrived);
    connect(m_pieces.get(), &PieceReader::finished, this, &BroadcastReader::finished);
    m_pieces->start(m_stream.address(), m_playlist);
}

} // namespace lmp::core::broadcast
