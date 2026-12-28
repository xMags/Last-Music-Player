#pragma once

#include <QString>
#include <QtGlobal>

#include "platform/ISingleInstance.h"

namespace lmp::platform::windows {

// One running copy, enforced with a named mutex; the running copy's window
// is found by a mark, or else by its title. The mutex name and the title are
// part of the installed identity. The second copy does not show that window
// itself: it posts the activation message, and the running copy restores its
// own window (Qt would otherwise still take a window shown from outside as
// hidden). A link the second copy was started with follows as WM_COPYDATA,
// marked with the same message number.
class WindowsSingleInstance final : public ISingleInstance {
public:
    WindowsSingleInstance(QString mutexName, QString windowTitle);
    ~WindowsSingleInstance() override;

    WindowsSingleInstance(const WindowsSingleInstance&) = delete;
    WindowsSingleInstance& operator=(const WindowsSingleInstance&) = delete;

    [[nodiscard]] bool tryAcquire() override;
    void activateExistingWindow(const QString& link) override;

    // The registered message a second copy posts to the running copy's
    // window (WindowsActivationRequests); 0 when it could not be registered.
    [[nodiscard]] static unsigned int activationMessage();
    // Marks this copy's main window, so a second copy finds that window and
    // not another one with the same title (a folder of that name open in
    // Explorer), nor that of a copy with another mutex name.
    void markMainWindow(quintptr window) const;

private:
    QString m_mutexName;
    QString m_windowTitle;
    // The mutex handle (a Win32 HANDLE), owned while this copy holds it.
    void* m_mutex = nullptr;
};

} // namespace lmp::platform::windows
