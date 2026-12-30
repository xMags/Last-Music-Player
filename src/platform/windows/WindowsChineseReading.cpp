#include "platform/windows/WindowsChineseReading.h"

#include <windows.h>

#include <icu.h>

#include <memory>
#include <string>

namespace lmp::platform::windows {

namespace {

// Loaded by hand: an older Windows 10 does not have the library, and the app
// must start there too.
struct UnicodeLibrary {
    decltype(&::utrans_openU) open = nullptr;
    decltype(&::utrans_transUChars) convert = nullptr;
    decltype(&::utrans_close) close = nullptr;

    [[nodiscard]] bool isThere() const { return open && convert && close; }
};

template <typename Function>
[[nodiscard]] Function functionOf(HMODULE library, const char* name)
{
    return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(library, name)));
}

[[nodiscard]] UnicodeLibrary loadLibrary()
{
    const HMODULE library = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!library) {
        return {};
    }
    return {.open = functionOf<decltype(&::utrans_openU)>(library, "utrans_openU"),
            .convert = functionOf<decltype(&::utrans_transUChars)>(library, "utrans_transUChars"),
            .close = functionOf<decltype(&::utrans_close)>(library, "utrans_close")};
}

[[nodiscard]] QString read(const UnicodeLibrary& library, const QString& text)
{
    UErrorCode error = U_ZERO_ERROR;
    const std::unique_ptr<UTransliterator, decltype(library.close)> converter(
        library.open(u"Han-Latin", -1, UTRANS_FORWARD, nullptr, 0, nullptr, &error), library.close);
    if (U_FAILURE(error) || !converter) {
        return text;
    }

    // A character is said in six letters and a space at the most.
    constexpr qsizetype LongestReading = 8;
    std::u16string buffer = text.toStdU16String();
    int32_t length = static_cast<int32_t>(buffer.size());
    int32_t limit = length;
    buffer.resize(static_cast<std::size_t>(text.size() * LongestReading + 1));
    library.convert(converter.get(), buffer.data(), &length, static_cast<int32_t>(buffer.size()), 0, &limit, &error);
    return U_FAILURE(error) ? text : QString::fromUtf16(buffer.data(), length);
}

} // namespace

std::function<QString(const QString&)> chineseReading()
{
    const UnicodeLibrary library = loadLibrary();
    if (!library.isThere()) {
        return {};
    }
    return [library](const QString& text) { return read(library, text); };
}

} // namespace lmp::platform::windows
