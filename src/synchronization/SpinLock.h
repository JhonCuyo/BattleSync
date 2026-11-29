#pragma once
#include <atomic>

namespace bs {

// Spinlock breve basado en std::atomic_flag. Solo para secciones críticas
// cortas y experimentos controlados; NUNCA para esperas prolongadas.
class SpinLock {
public:
    SpinLock() = default;
    SpinLock(const SpinLock&) = delete;
    SpinLock& operator=(const SpinLock&) = delete;

    void lock() noexcept {
        while (flag_.test_and_set(std::memory_order_acquire)) {
            ++spins_;
            while (flag_.test(std::memory_order_relaxed)) {
                ++spins_;
            }
        }
    }

    bool try_lock() noexcept {
        if (!flag_.test_and_set(std::memory_order_acquire)) return true;
        ++spins_; // contención observada por un intento fallido
        return false;
    }

    void unlock() noexcept { flag_.clear(std::memory_order_release); }

    unsigned long long spins() const noexcept { return spins_.load(std::memory_order_relaxed); }

private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
    std::atomic<unsigned long long> spins_{0};
};

class SpinGuard {
public:
    explicit SpinGuard(SpinLock& lock) : lock_(lock) { lock_.lock(); }
    ~SpinGuard() { lock_.unlock(); }
    SpinGuard(const SpinGuard&) = delete;
    SpinGuard& operator=(const SpinGuard&) = delete;
private:
    SpinLock& lock_;
};

} // namespace bs
