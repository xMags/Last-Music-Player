#pragma once

#include <QtGlobal>

namespace lmp::platform {

// Where the address of a live broadcast may lead.
enum class BroadcastReach : quint8 {
    // From a service of the user's own, which may run at home.
    Anywhere,
    // From a list that strangers fill: never to this PC or the home network.
    InternetOnly,
};

} // namespace lmp::platform
