#pragma once

#include <QString>

namespace lmp::platform::windows {

// Windows takes the name and icon it shows for the app's media session from a Start menu
// shortcut that carries its AppUserModelID. The installer writes one; a copy that runs
// without being installed adds its own here, or Windows calls it "Unknown app".
class WindowsStartMenuEntry {
public:
    // What a shortcut opens and the AppUserModelID it carries; both empty when there is
    // no shortcut to read.
    struct Shortcut {
        QString program;
        QString appUserModelId;
    };

    // Adds "`name`.lnk" for the running program unless Windows already knows
    // `appUserModelId`, and corrects one whose program has moved. A shortcut of that name
    // to anything else is left alone. Reads and writes files and asks the shell, so it
    // belongs on a worker thread.
    static void ensure(const QString& name, const QString& appUserModelId);

    // The two halves of ensure(). The calling thread must have COM.
    [[nodiscard]] static Shortcut read(const QString& file);
    [[nodiscard]] static bool write(const QString& file, const Shortcut& shortcut);
};

} // namespace lmp::platform::windows
