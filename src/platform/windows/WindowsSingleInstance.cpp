#include "platform/windows/WindowsSingleInstance.h"

#include <QByteArray>
#include <QLoggingCategory>

#include <string>
#include <utility>

#include <windows.h>

namespace lmp::platform::windows {

namespace {

Q_LOGGING_CATEGORY(lcSingleInstance, "lmp.platform.singleinstance")

struct MarkedWindowSearch {
    std::wstring property;
    HWND window = nullptr;
};

// The property a running copy sets on its main window. It holds the copy's own
// name, as copies with other data folders can run at the same time.
std::wstring mainWindowProperty(const QString& mutexName)
{
    const QString property = QStringLiteral("LastMusicPlayer.MainWindow.") + mutexName;
    return property.toStdWString();
}

BOOL CALLBACK findMarkedWindow(HWND window, LPARAM parameter)
{
    auto* search = reinterpret_cast<MarkedWindowSearch*>(parameter);
    if (GetPropW(window, search->property.c_str()) == nullptr) {
        return TRUE;
    }
    search->window = window;
    return FALSE;
}

// How long the running copy may take to accept a link. It is only read there,
// so longer means that copy hangs.
constexpr UINT LinkTimeoutMs = 2000;

void sendLink(HWND window, const QString& link)
{
    QByteArray text = link.toUtf8();
    COPYDATASTRUCT data{.dwData = WindowsSingleInstance::activationMessage(),
                        .cbData = static_cast<DWORD>(text.size()),
                        .lpData = text.data()};
    if (SendMessageTimeoutW(window, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data), SMTO_ABORTIFHUNG,
                            LinkTimeoutMs, nullptr)
        == 0) {
        qCWarning(lcSingleInstance) << "Could not hand the link to the running copy, error" << GetLastError();
    }
}

} // namespace

WindowsSingleInstance::WindowsSingleInstance(QString mutexName, QString windowTitle)
    : m_mutexName(std::move(mutexName))
    , m_windowTitle(std::move(windowTitle))
{
}

WindowsSingleInstance::~WindowsSingleInstance()
{
    if (m_mutex != nullptr) {
        ReleaseMutex(static_cast<HANDLE>(m_mutex));
        CloseHandle(static_cast<HANDLE>(m_mutex));
    }
}

bool WindowsSingleInstance::tryAcquire()
{
    if (m_mutex != nullptr) {
        return true;
    }
    const std::wstring name = m_mutexName.toStdWString();
    HANDLE mutex = CreateMutexW(nullptr, TRUE, name.c_str());
    if (mutex == nullptr) {
        // Without the mutex there is no way to tell; run rather than refuse.
        qCWarning(lcSingleInstance) << "Could not create the single-instance mutex, error"
                                    << GetLastError();
        return true;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return false;
    }
    m_mutex = mutex;
    return true;
}

void WindowsSingleInstance::markMainWindow(quintptr window) const
{
    // Any non-null value marks it; the property goes with the window.
    const std::wstring property = mainWindowProperty(m_mutexName);
    if (!SetPropW(reinterpret_cast<HWND>(window), property.c_str(), reinterpret_cast<HANDLE>(1))) {
        qCWarning(lcSingleInstance) << "Could not mark the main window, error" << GetLastError();
    }
}

unsigned int WindowsSingleInstance::activationMessage()
{
    static const UINT message = RegisterWindowMessageW(L"LastMusicPlayer.Activate");
    return message;
}

void WindowsSingleInstance::activateExistingWindow(const QString& link)
{
    // The marked window; a copy that does not mark it (an earlier version) is
    // found by its title.
    MarkedWindowSearch search{mainWindowProperty(m_mutexName)};
    EnumWindows(&findMarkedWindow, reinterpret_cast<LPARAM>(&search));
    HWND window = search.window;
    if (window == nullptr) {
        const std::wstring title = m_windowTitle.toStdWString();
        window = FindWindowW(nullptr, title.c_str());
    }
    if (window == nullptr) {
        return;
    }
    // The running copy may take the foreground: this process has it now
    // (the user just started it), and may hand it on.
    DWORD processId = 0;
    if (GetWindowThreadProcessId(window, &processId) != 0 && processId != 0) {
        AllowSetForegroundWindow(processId);
    }
    const UINT message = activationMessage();
    if (message == 0 || !PostMessageW(window, message, 0, 0)) {
        qCWarning(lcSingleInstance) << "Could not ask the running copy to show itself, error" << GetLastError();
    }
    if (message != 0 && !link.isEmpty()) {
        sendLink(window, link);
    }
}

} // namespace lmp::platform::windows
