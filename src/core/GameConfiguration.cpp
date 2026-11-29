#include "GameConfiguration.h"
#include <algorithm>

namespace bs {

GameConfiguration GameConfiguration::sanitized() const {
    GameConfiguration c = *this;
    c.difficulty = std::clamp(c.difficulty, 0, 2);
    c.speed = std::clamp(c.speed, 0.25, 4.0);
    c.initialPotions = std::clamp(c.initialPotions, 1, 10);
    c.stationCapacity = std::clamp(c.stationCapacity, 1, 4);
    c.bossHp = std::clamp(c.bossHp, 500, 5000);
    if (c.seed == 0) c.seed = 1;
    return c;
}

QString GameConfiguration::difficultyName() const {
    switch (difficulty) {
    case 0: return QStringLiteral("Novato");
    case 2: return QStringLiteral("Pesadilla");
    default: return QStringLiteral("Normal");
    }
}

} // namespace bs
