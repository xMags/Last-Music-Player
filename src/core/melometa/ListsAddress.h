#pragma once

#include <QString>
#include <QUrl>

namespace lmp::core::melometa {

// LMP_LISTS_ADDRESS: where a developer run downloads the lists from (Debug
// builds only).
inline constexpr const char* ListsAddressVariable = "LMP_LISTS_ADDRESS";

enum class ListsHost {
    Published,
    // May also be this machine over plain http.
    Developer,
};

// `text` as the folder the lists are in, ending in "/"; empty unless it is a
// plain https address.
[[nodiscard]] QUrl listsFolderUrl(const QString& text, ListsHost host);

// Where the lists are published; empty while they are not.
[[nodiscard]] QUrl listsAddress();

} // namespace lmp::core::melometa
