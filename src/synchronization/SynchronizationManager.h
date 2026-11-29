#pragma once
#include "Types.h"
#include <atomic>

namespace bs {

// Contadores de instrumentación reales: se incrementan desde las secciones
// críticas y desde el sistema de mensajes del motor de combate.
class SynchronizationManager {
public:
    void noteLockAcquired() { lockAcquisitions_.fetch_add(1, std::memory_order_relaxed); }
    void noteLockReleased() { lockReleases_.fetch_add(1, std::memory_order_relaxed); }
    void noteMessagePublished() { messagesPublished_.fetch_add(1, std::memory_order_relaxed); }
    void noteMessageProcessed() { messagesProcessed_.fetch_add(1, std::memory_order_relaxed); }
    void noteConflict() { conflicts_.fetch_add(1, std::memory_order_relaxed); }
    void noteCriticalSection() { criticalSections_.fetch_add(1, std::memory_order_relaxed); }
    void noteSpinOperation(unsigned long long n = 1) { spinOperations_.fetch_add(n, std::memory_order_relaxed); }

    SyncSnapshot snapshot() const {
        return SyncSnapshot{
            lockAcquisitions_.load(std::memory_order_relaxed),
            lockReleases_.load(std::memory_order_relaxed),
            messagesProcessed_.load(std::memory_order_relaxed),
            messagesPublished_.load(std::memory_order_relaxed),
            conflicts_.load(std::memory_order_relaxed),
            criticalSections_.load(std::memory_order_relaxed),
            spinOperations_.load(std::memory_order_relaxed)
        };
    }

    unsigned long long conflicts() const { return conflicts_.load(std::memory_order_relaxed); }

private:
    std::atomic<unsigned long long> lockAcquisitions_{0};
    std::atomic<unsigned long long> lockReleases_{0};
    std::atomic<unsigned long long> messagesPublished_{0};
    std::atomic<unsigned long long> messagesProcessed_{0};
    std::atomic<unsigned long long> conflicts_{0};
    std::atomic<unsigned long long> criticalSections_{0};
    std::atomic<unsigned long long> spinOperations_{0};
};

} // namespace bs
