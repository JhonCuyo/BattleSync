#pragma once
#include "Types.h"
#include <QString>
#include <cstdint>

namespace bs {

struct GameEvent {
    std::uint64_t id = 0;
    EventType type = EventType::System;
    int actorId = -1;
    int targetId = -1;
    int value = 0;
    int elapsedMs = 0;
    QString text;
    QString mechanism;
};

} // namespace bs
