// The files the Windows audio player decodes itself, because the system has
// no decoder for them (core/decoding). Otherwise they play like any source.

#include "platform/windows/WindowsAudioPlayerNative.h"
#include "platform/windows/WindowsSoundFileSource.h"

#include "core/decoding/SoundFile.h"

#include <QtConcurrentRun>

#include <memory>
#include <utility>

namespace lmp::platform::windows {

namespace {

using core::decoding::SoundFile;
using OpenedFile = core::Result<std::unique_ptr<SoundFile>>;

} // namespace

void WindowsAudioPlayer::openOwnFile(quint64 loadId, const QUrl& source, const LoadFailure& ifUnreadable)
{
    // Nothing of the earlier load may start again while this one is read.
    const std::optional<QString> failure = media::runPlayerCall("Clear", [this]() {
        m_native->player.Pause();
        m_native->player.Source(nullptr);
    });
    if (failure) {
        failLater(loadId, ErrorKind::Unknown, *failure);
        return;
    }
    m_isReadingFile = true;
    // Shared, since a future's result has to be copyable.
    QtConcurrent::run([path = source.toLocalFile()]() { return std::make_shared<OpenedFile>(SoundFile::open(path)); })
        .then(this, [this, loadId, ifUnreadable](const std::shared_ptr<OpenedFile>& opened) {
            if (loadId != m_loadId || !hasActiveLoad()) {
                return;
            }
            m_isReadingFile = false;
            if (!*opened) {
                fail(ifUnreadable.kind, ifUnreadable.detail + QStringLiteral("; ") + opened->failure().detail);
                return;
            }
            playOwnFile(loadId, std::move(*opened).value());
        });
}

void WindowsAudioPlayer::playOwnFile(quint64 loadId, std::unique_ptr<SoundFile> file)
{
    m_native->ownFileFormat = file->storedFormat();
    // A start position is applied before playing, so play waits for it.
    const bool playNow = m_wantsPlay && m_startAtSeconds <= 0.0;
    const std::optional<QString> failure = media::runPlayerCall("Open file", [this, loadId, &file, playNow]() {
        m_native->use(loadId, makeSoundFileSource(std::move(file)), playNow);
    });
    if (failure) {
        fail(ErrorKind::SourceNotSupported, *failure);
    }
}

} // namespace lmp::platform::windows
