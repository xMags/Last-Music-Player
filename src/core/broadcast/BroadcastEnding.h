#pragma once

#include <QtGlobal>

namespace lmp::core::broadcast {

// Why nothing more comes from a station.
enum class BroadcastEnding : quint8 {
    // The station closed it.
    Ended,
    // It can't be reached, or fell silent.
    Failed,
    // It answers, with something that is not sound this app can join.
    NotUnderstood,
};

} // namespace lmp::core::broadcast
