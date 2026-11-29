#pragma once
#include "Character.h"
#include <memory>
#include <vector>

namespace bs {

// Las cinco clases comparten la base pero poseen IA, rangos y prioridades propias.

class Warrior final : public Character {
public:
    Warrior(int id, double x, double y);
    void think(BattleContext& ctx) override;
};

class Mage final : public Character {
public:
    Mage(int id, double x, double y);
    void think(BattleContext& ctx) override;
};

class Archer final : public Character {
public:
    Archer(int id, double x, double y);
    void think(BattleContext& ctx) override;
};

class Assassin final : public Character {
public:
    Assassin(int id, double x, double y);
    void think(BattleContext& ctx) override;
};

class Healer final : public Character {
public:
    Healer(int id, double x, double y);
    void think(BattleContext& ctx) override;
};

// Fábrica centralizada: ids 0..4 y posiciones iniciales equilibradas.
std::vector<std::shared_ptr<Character>> createHeroes(int potionsPerHero);

} // namespace bs
