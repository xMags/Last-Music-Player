#include "platform/windows/WindowsActivationRequests.h"

#include "platform/windows/WindowsSingleInstance.h"

#include <optional>

#include <windows.h>

namespace lmp::platform::windows {

namespace {

// More than any link of ours; anything longer is not read.
constexpr DWORD LongestLinkBytes = 4096;

// The link in `message`, or nothing when it carries none of ours.
std::optional<QString> linkIn(const MSG& message, unsigned int mark)
{
    if (message.message != WM_COPYDATA) {
        return std::nullopt;
    }
    const auto* data = reinterpret_cast<const COPYDATASTRUCT*>(message.lParam);
    if (data == nullptr || data->dwData != mark || data->lpData == nullptr || data->cbData > LongestLinkBytes) {
        return std::nullopt;
    }
    return QString::fromUtf8(static_cast<const char*>(data->lpData), static_cast<qsizetype>(data->cbData));
}

} // namespace

WindowsActivationRequests::WindowsActivationRequests(QObject* parent)
    : QObject(parent)
    , m_message(WindowsSingleInstance::activationMessage())
    , m_quitMessage(quitMessage())
{
}

unsigned int WindowsActivationRequests::quitMessage()
{
    // tools/PlayerProcess.ps1 registers the same name.
    static const UINT message = RegisterWindowMessageW(L"LastMusicPlayer.Quit");
    return message;
}

bool WindowsActivationRequests::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
    if (m_message == 0 || eventType != "windows_generic_MSG" || message == nullptr) {
        return false;
    }
    const MSG* msg = static_cast<const MSG*>(message);
    if (const std::optional<QString> link = linkIn(*msg, m_message)) {
        // The other copy waits for the answer: the link is followed after it.
        QMetaObject::invokeMethod(this, [this, link]() { emit linkReceived(*link); }, Qt::QueuedConnection);
        if (result != nullptr) {
            *result = TRUE;
        }
        return true;
    }
    if (m_quitMessage != 0 && msg->message == m_quitMessage) {
        emit quitRequested();
    } else if (msg->message == m_message) {
        emit activationRequested();
    } else {
        return false;
    }
    if (result != nullptr) {
        *result = 0;
    }
    return true;
}

} // namespace lmp::platform::windows
