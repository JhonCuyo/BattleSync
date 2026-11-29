#include "SharedResources.h"
#include <algorithm>
#include <chrono>
#include <thread>

namespace bs {

PotionPool::PotionPool(int initial, bool synchronized, SynchronizationManager& sync)
    : potions_(initial), initial_(initial), synchronized_(synchronized), sync_(sync),
      unsafePotions_(initial) {}

bool PotionPool::request(int heroId) {
    Q_UNUSED(heroId);
    if (synchronized_) {
        std::lock_guard lock(mutex_);
        lockHeld_.fetch_add(1, std::memory_order_relaxed);
        sync_.noteLockAcquired();
        sync_.noteCriticalSection();
        const bool ok = potions_ > 0;
        if (ok) --potions_;
        sync_.noteLockReleased();
        lockHeld_.fetch_sub(1, std::memory_order_relaxed);
        return ok;
    }

    // Demostración controlada: dos lecturas atómicas separadas permiten que
    // varios hilos observes el mismo valor antes de escribir (pérdida lógica).
    const int observed = unsafePotions_.load(std::memory_order_relaxed);
    if (observed <= 0) return false;
    std::this_thread::sleep_for(std::chrono::microseconds(600));
    unsafePotions_.store(observed - 1, std::memory_order_relaxed);
    const int total = claims_.fetch_add(1, std::memory_order_relaxed) + 1;
    if (total > initial_) sync_.noteConflict();
    return true;
}

void PotionPool::release(int heroId) {
    Q_UNUSED(heroId);
    if (synchronized_) {
        std::lock_guard lock(mutex_);
        lockHeld_.fetch_add(1, std::memory_order_relaxed);
        sync_.noteLockAcquired();
        sync_.noteCriticalSection();
        potions_ = std::min(initial_, potions_ + 1);
        sync_.noteLockReleased();
        lockHeld_.fetch_sub(1, std::memory_order_relaxed);
        return;
    }
    int observed = unsafePotions_.load(std::memory_order_relaxed);
    while (observed < initial_
           && !unsafePotions_.compare_exchange_weak(observed, observed + 1,
                                                    std::memory_order_relaxed)) {}
}

int PotionPool::available() const {
    if (synchronized_) {
        std::lock_guard lock(mutex_);
        return potions_;
    }
    return unsafePotions_.load(std::memory_order_relaxed);
}

ResourceSnapshot PotionPool::snapshot(int capacity, int occupied, int waiting,
                                      bool chestOpen, int chestRemaining, int rewards) const {
    ResourceSnapshot s;
    s.potionsAvailable = available();
    s.potionsInitial = initial_;
    s.stationCapacity = capacity;
    s.stationOccupied = occupied;
    s.stationWaiting = waiting;
    s.chestOpen = chestOpen;
    s.chestRemaining = chestRemaining;
    s.rewardsClaimed = rewards;
    s.potionsLocked = lockHeld_.load(std::memory_order_relaxed);
    return s;
}

HealingStation::HealingStation(int capacity, bool synchronized, SynchronizationManager& sync)
    : capacity_(capacity), synchronized_(synchronized), sync_(sync), slots_(capacity) {}

bool HealingStation::acquire(std::stop_token stop, int heroId) {
    {
        std::lock_guard lock(mutex_);
        if (closed_) return false;
        waiting_.insert(heroId);
        changed_.notify_all();
    }

    bool admitted = false;
    bool permitTaken = false;
    if (synchronized_) {
        // try_acquire_for sondea el stop_token: ningún hilo queda bloqueado
        // indefinidamente cuando se detiene la partida.
        while (!stop.stop_requested()) {
            if (slots_.try_acquire_for(std::chrono::milliseconds(20))) {
                admitted = true;
                permitTaken = true;
                break;
            }
        }
    } else {
        // Demo controlada: contador atómico leído y escrito por separado.
        const int observed = std::max(0, unsafeOccupied_.load(std::memory_order_relaxed));
        if (observed <= capacity_) {
            std::this_thread::sleep_for(std::chrono::microseconds(400));
            unsafeOccupied_.store(observed + 1, std::memory_order_relaxed);
            admitted = true;
        }
        // Solo se registra conflicto si la ocupación observada excede la capacidad.
        if (admitted && observed + 1 > capacity_) sync_.noteConflict();
    }

    {
        std::lock_guard lock(mutex_);
        waiting_.erase(heroId);
        // Si la estación se cerró mientras esperábamos, devolvemos el permiso
        // y rechazamos la entrada: nunca se entra en una estación cerrada.
        if (admitted && closed_ && permitTaken) {
            slots_.release();
            admitted = false;
            permitTaken = false;
        }
        if (admitted) occupied_.insert(heroId);
        changed_.notify_all();
    }
    if (!admitted) return false;

    lockHeld_.fetch_add(1, std::memory_order_relaxed);
    sync_.noteLockAcquired();
    sync_.noteCriticalSection();
    return true;
}

void HealingStation::release(int heroId) {
    {
        std::lock_guard lock(mutex_);
        // erase devuelve 0 si el héroe nunca entró o si ya se liberó: evita
        // liberar dos veces el mismo permiso.
        if (occupied_.erase(heroId) == 0) return;
        changed_.notify_all();
    }
    if (synchronized_) {
        slots_.release();
    } else {
        int observed = unsafeOccupied_.load(std::memory_order_relaxed);
        while (observed > 0
               && !unsafeOccupied_.compare_exchange_weak(observed, observed - 1,
                                                         std::memory_order_relaxed)) {}
    }
    sync_.noteLockReleased();
    lockHeld_.fetch_sub(1, std::memory_order_relaxed);
}

void HealingStation::shutdown() {
    std::size_t held = 0;
    {
        std::lock_guard lock(mutex_);
        closed_ = true;
        held = occupied_.size();
        occupied_.clear();
        waiting_.clear();
        changed_.notify_all();
    }
    if (synchronized_) {
        for (std::size_t i = 0; i < held; ++i) {
            slots_.release();
            sync_.noteLockReleased();
            lockHeld_.fetch_sub(1, std::memory_order_relaxed);
        }
    } else {
        unsafeOccupied_.store(0, std::memory_order_relaxed);
        for (std::size_t i = 0; i < held; ++i) {
            sync_.noteLockReleased();
            lockHeld_.fetch_sub(1, std::memory_order_relaxed);
        }
    }
}

int HealingStation::occupied() const {
    std::lock_guard lock(mutex_);
    return static_cast<int>(occupied_.size());
}

int HealingStation::waiting() const {
    std::lock_guard lock(mutex_);
    return static_cast<int>(waiting_.size());
}

RewardChest::RewardChest(bool synchronized, SynchronizationManager& sync)
    : synchronized_(synchronized), sync_(sync) {
    const char* names[] = {"Espada de la Aurora", "Amuleto Abisal", "Corona de Ceniza",
                           "Poción Dorada", "Sello del Guardián", "Reliquia Carmesí"};
    for (int i = 0; i < 6; ++i) items_.push_back({i + 1, names[i]});
}

void RewardChest::open() {
    std::lock_guard lock(mutex_);
    open_ = true;
}

bool RewardChest::isOpen() const {
    std::lock_guard lock(mutex_);
    return open_;
}

int RewardChest::claim() {
    if (!isOpen()) return -1;

    if (synchronized_) {
        lockHeld_.fetch_add(1, std::memory_order_relaxed);
        sync_.noteLockAcquired();
        std::lock_guard lock(mutex_);
        sync_.noteCriticalSection();
        if (claims_.load(std::memory_order_relaxed) >= static_cast<int>(items_.size())) {
            lockHeld_.fetch_sub(1, std::memory_order_relaxed);
            sync_.noteLockReleased();
            return -1;
        }
        const int index = static_cast<int>(claims_.fetch_add(1, std::memory_order_relaxed));
        lockHeld_.fetch_sub(1, std::memory_order_relaxed);
        sync_.noteLockReleased();
        return items_.at(index).id;
    }

    // Sin protección lógica: índice leído, pausa controlada, índice escrito.
    const int observed = nextUnsafe_.load(std::memory_order_relaxed);
    if (observed >= static_cast<int>(items_.size())) return -1;
    std::this_thread::sleep_for(std::chrono::microseconds(400));
    nextUnsafe_.store(observed + 1, std::memory_order_relaxed);
    const int total = claims_.fetch_add(1, std::memory_order_relaxed) + 1;
    const int id = items_.at(observed).id;
    // La infraestructura de reporte sí está protegida: detectamos duplicados
    // lógicos sin introducir carreras de datos sobre memoria ordinaria.
    {
        std::lock_guard lock(mutex_);
        if (!claimedIds_.insert(id).second) sync_.noteConflict();
    }
    if (total > static_cast<int>(items_.size())) sync_.noteConflict();
    return id;
}

QString RewardChest::itemName(int id) const {
    std::lock_guard lock(mutex_);
    for (const auto& item : items_) if (item.id == id) return QString::fromStdString(item.name);
    return QStringLiteral("Objeto desconocido");
}

int RewardChest::remaining() const {
    if (synchronized_) {
        const int used = static_cast<int>(claims_.load(std::memory_order_relaxed));
        return std::max(0, static_cast<int>(items_.size()) - used);
    }
    return std::max(0, static_cast<int>(items_.size()) - nextUnsafe_.load(std::memory_order_relaxed));
}

int RewardChest::claimed() const {
    return static_cast<int>(claims_.load(std::memory_order_relaxed));
}

} // namespace bs
