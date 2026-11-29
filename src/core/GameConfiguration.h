#pragma once
#include "Types.h"

namespace bs {

struct GameConfiguration {
    GameMode mode = GameMode::Automatic;
    HeroClass manualClass = HeroClass::Warrior;
    bool synchronization = true;
    int difficulty = 1;            // 0 = Novato, 1 = Normal, 2 = Pesadilla
    double speed = 1.0;            // 0.25 .. 4.0
    int initialPotions = 5;        // 1 .. 10
    int stationCapacity = 2;       // 1 .. 4
    int seed = 12345;
    int bossHp = 2000;
    // Modo de demostración: los héroes no atacan ni se curan, permite
    // verificar la derrota y el apagado ordenado de los seis hilos.
    bool passiveHeroes = false;

    // Aplica límites seguros: nunca confiamos en valores de la interfaz.
    GameConfiguration sanitized() const;
    QString difficultyName() const;
};

} // namespace bs
