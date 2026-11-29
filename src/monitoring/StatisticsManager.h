#pragma once
#include "Types.h"
#include <atomic>

namespace bs {

// Agregador global: operaciones compuestas protegidas con atómicos
// apropiados (contadores) y derivación de métricas a partir de instantáneas.
class StatisticsManager {
public:
    void addDamage(long long n) { totalDamage_.fetch_add(n, std::memory_order_relaxed); }
    void addHealing(long long n) { totalHealing_.fetch_add(n, std::memory_order_relaxed); }
    void addAttack() { totalAttacks_.fetch_add(1, std::memory_order_relaxed); }
    void addPotion() { totalPotionsUsed_.fetch_add(1, std::memory_order_relaxed); }
    void addReward() { totalRewards_.fetch_add(1, std::memory_order_relaxed); }

    void reset() {
        totalDamage_.store(0, std::memory_order_relaxed);
        totalHealing_.store(0, std::memory_order_relaxed);
        totalAttacks_.store(0, std::memory_order_relaxed);
        totalPotionsUsed_.store(0, std::memory_order_relaxed);
        totalRewards_.store(0, std::memory_order_relaxed);
    }

    void fill(GlobalStatsSnapshot& out) const {
        out.totalDamage = totalDamage_.load(std::memory_order_relaxed);
        out.totalHealing = totalHealing_.load(std::memory_order_relaxed);
        out.totalAttacks = totalAttacks_.load(std::memory_order_relaxed);
        out.totalPotionsUsed = totalPotionsUsed_.load(std::memory_order_relaxed);
        out.totalRewards = totalRewards_.load(std::memory_order_relaxed);
    }

    long long totalDamage() const { return totalDamage_.load(std::memory_order_relaxed); }
    long long totalHealing() const { return totalHealing_.load(std::memory_order_relaxed); }

private:
    std::atomic<long long> totalDamage_{0};
    std::atomic<long long> totalHealing_{0};
    std::atomic<long long> totalAttacks_{0};
    std::atomic<long long> totalPotionsUsed_{0};
    std::atomic<long long> totalRewards_{0};
};

} // namespace bs
