#pragma once
#include "SynchronizationManager.h"
#include "Types.h"
#include <atomic>
#include <condition_variable>
#include <semaphore> // std::counting_semaphore (C++20)
#include <mutex>
#include <set>
#include <stop_token>
#include <string>
#include <vector>

namespace bs {

// Mútex: consume cada poción exactamente una vez. En modo sin sincronización
// se simula una lectura/escritura separada sobre un atómico (sin carrera de datos
// real, pero con pérdida lógica de actualizaciones).
class PotionPool {
public:
    PotionPool(int initial, bool synchronized, SynchronizationManager& sync);

    bool request(int heroId);
    // Devuelve una poción concedida que no pudo completarse (curación rechazada).
    void release(int heroId);
    int available() const;
    ResourceSnapshot snapshot(int capacity, int occupied, int waiting,
                              bool chestOpen, int chestRemaining, int rewards) const;

private:
    mutable std::mutex mutex_;
    int potions_ = 0;
    int initial_ = 0;
    bool synchronized_ = true;
    SynchronizationManager& sync_;
    std::atomic<int> unsafePotions_{0};
    std::atomic<int> claims_{0};
    std::atomic<int> lockHeld_{0};
};

// Monitor: semáforo contador + variable de condición + datos encapsulados.
// Adquisición cancelable mediante stop_token para garantizar apagado limpio.
class HealingStation {
public:
    explicit HealingStation(int capacity, bool synchronized, SynchronizationManager& sync);

    // Registra al héroe como esperando y adquiere un permiso o lo rechaza al detenerse.
    bool acquire(std::stop_token stop, int heroId);
    void release(int heroId);
    void shutdown();

    int occupied() const;
    int waiting() const;
    int capacity() const { return capacity_; }
    int lockHeld() const { return lockHeld_.load(std::memory_order_relaxed); }

private:
    const int capacity_;
    const bool synchronized_;
    SynchronizationManager& sync_;
    std::counting_semaphore<4> slots_;
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    std::set<int> occupied_;
    std::set<int> waiting_;
    bool closed_ = false;
    std::atomic<int> unsafeOccupied_{0};
    std::atomic<int> lockHeld_{0};
};

// RAII para permisos de la estación: garantiza una única liberación.
class StationPermit {
public:
    explicit StationPermit(HealingStation& station, int heroId, bool active = true)
        : station_(station), heroId_(heroId), active_(active) {}
    ~StationPermit() { if (active_) station_.release(heroId_); }
    StationPermit(const StationPermit&) = delete;
    StationPermit& operator=(const StationPermit&) = delete;
    bool active() const { return active_; }
private:
    HealingStation& station_;
    int heroId_;
    bool active_;
};

struct RewardItem {
    int id = 0;
    std::string name;
};

// Mútex: entrega única de objetos con identificador único.
class RewardChest {
public:
    explicit RewardChest(bool synchronized, SynchronizationManager& sync);

    void open();
    bool isOpen() const;
    // Devuelve un ID único (>=0) o -1 si no hay recompensas.
    int claim();
    QString itemName(int id) const;
    int remaining() const;
    int claimed() const;
    int lockHeld() const { return lockHeld_.load(std::memory_order_relaxed); }

private:
    const bool synchronized_;
    SynchronizationManager& sync_;
    mutable std::mutex mutex_;
    std::vector<RewardItem> items_;
    std::set<int> claimedIds_;   // infraestructura de reporte (protegida siempre)
    std::atomic<int> nextUnsafe_{0};
    std::atomic<int> claims_{0};
    std::atomic<int> lockHeld_{0};
    bool open_ = false;
};

} // namespace bs
