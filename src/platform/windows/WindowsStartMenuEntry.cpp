#include "platform/windows/WindowsStartMenuEntry.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStandardPaths>

#include <array>
#include <string>

#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
// These two need the types of the ones above.
#include <propkey.h>
#include <propvarutil.h>

#include <winrt/base.h>

namespace lmp::platform::windows {

namespace {

Q_LOGGING_CATEGORY(lcStartMenu, "lmp.platform.startmenu")

// COM on a worker thread, for as long as this lives.
class ShellApartment {
public:
    ShellApartment()
        : m_result(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))
    {
    }
    ~ShellApartment()
    {
        if (SUCCEEDED(m_result)) {
            CoUninitialize();
        }
    }
    Q_DISABLE_COPY_MOVE(ShellApartment)

private:
    HRESULT m_result;
};

[[nodiscard]] std::wstring nativePath(const QString& path)
{
    return QDir::toNativeSeparators(path).toStdWString();
}

[[nodiscard]] bool isSameFile(const QString& first, const QString& second)
{
    return QDir::cleanPath(first).compare(QDir::cleanPath(second), Qt::CaseInsensitive) == 0;
}

// Whether any shortcut in the Start menu carries the id.
[[nodiscard]] bool isKnownToWindows(const QString& appUserModelId)
{
    const std::wstring place = (QStringLiteral("shell:AppsFolder\\") + appUserModelId).toStdWString();
    winrt::com_ptr<IShellItem> app;
    return SUCCEEDED(SHCreateItemFromParsingName(place.c_str(), nullptr, IID_PPV_ARGS(app.put())));
}

[[nodiscard]] QString idOf(IShellLinkW& link)
{
    winrt::com_ptr<IPropertyStore> properties;
    if (FAILED(link.QueryInterface(IID_PPV_ARGS(properties.put())))) {
        return {};
    }
    PROPVARIANT value;
    PropVariantInit(&value);
    QString id;
    if (SUCCEEDED(properties->GetValue(PKEY_AppUserModel_ID, &value)) && value.vt == VT_LPWSTR) {
        id = QString::fromWCharArray(value.pwszVal);
    }
    PropVariantClear(&value);
    return id;
}

[[nodiscard]] HRESULT setId(IShellLinkW& link, const QString& appUserModelId)
{
    winrt::com_ptr<IPropertyStore> properties;
    HRESULT result = link.QueryInterface(IID_PPV_ARGS(properties.put()));
    if (FAILED(result)) {
        return result;
    }
    PROPVARIANT value;
    result = InitPropVariantFromString(appUserModelId.toStdWString().c_str(), &value);
    if (FAILED(result)) {
        return result;
    }
    result = properties->SetValue(PKEY_AppUserModel_ID, value);
    PropVariantClear(&value);
    return FAILED(result) ? result : properties->Commit();
}

[[nodiscard]] HRESULT writeLink(const QString& file, const WindowsStartMenuEntry::Shortcut& shortcut)
{
    winrt::com_ptr<IShellLinkW> link;
    HRESULT result = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(link.put()));
    if (FAILED(result)) {
        return result;
    }
    result = link->SetPath(nativePath(shortcut.program).c_str());
    if (FAILED(result)) {
        return result;
    }
    result = link->SetWorkingDirectory(nativePath(QFileInfo(shortcut.program).absolutePath()).c_str());
    if (FAILED(result)) {
        return result;
    }
    result = setId(*link, shortcut.appUserModelId);
    if (FAILED(result)) {
        return result;
    }
    winrt::com_ptr<IPersistFile> storage;
    result = link->QueryInterface(IID_PPV_ARGS(storage.put()));
    return FAILED(result) ? result : storage->Save(nativePath(file).c_str(), TRUE);
}

} // namespace

void WindowsStartMenuEntry::ensure(const QString& name, const QString& appUserModelId)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    if (folder.isEmpty()) {
        return;
    }
    const ShellApartment apartment;
    const QString file = QDir(folder).filePath(name + QStringLiteral(".lnk"));
    const QString program = QCoreApplication::applicationFilePath();

    if (!QFileInfo::exists(file)) {
        if (isKnownToWindows(appUserModelId)) {
            return;
        }
    } else {
        const Shortcut current = read(file);
        const bool isOurs = current.appUserModelId == appUserModelId || isSameFile(current.program, program);
        const bool isRight = current.appUserModelId == appUserModelId && QFileInfo::exists(current.program);
        if (!isOurs || isRight) {
            return;
        }
    }
    [[maybe_unused]] const bool written = write(file, {.program = program, .appUserModelId = appUserModelId});
}

WindowsStartMenuEntry::Shortcut WindowsStartMenuEntry::read(const QString& file)
{
    winrt::com_ptr<IShellLinkW> link;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(link.put())))) {
        return {};
    }
    winrt::com_ptr<IPersistFile> storage;
    if (FAILED(link->QueryInterface(IID_PPV_ARGS(storage.put())))
        || FAILED(storage->Load(nativePath(file).c_str(), STGM_READ))) {
        return {};
    }
    std::array<wchar_t, MAX_PATH> program{};
    if (FAILED(link->GetPath(program.data(), static_cast<int>(program.size()), nullptr, SLGP_RAWPATH))) {
        return {};
    }
    return {.program = QDir::fromNativeSeparators(QString::fromWCharArray(program.data())),
            .appUserModelId = idOf(*link)};
}

bool WindowsStartMenuEntry::write(const QString& file, const Shortcut& shortcut)
{
    const HRESULT result = writeLink(file, shortcut);
    if (FAILED(result)) {
        qCWarning(lcStartMenu) << "Could not write the Start menu shortcut, HRESULT"
                               << Qt::hex << static_cast<unsigned long>(result);
        return false;
    }
    return true;
}

} // namespace lmp::platform::windows
