#pragma once
#include <cstdint>
#include <mutex>
#include <vector>

namespace bs {

// Inventario individual: cada operación protegida por su propio mútex.
class Inventory {
public:
    void add(std::uint64_t itemId) {
        std::lock_guard lock(mutex_);
        items_.push_back(itemId);
    }

    bool consume(std::uint64_t itemId) {
        std::lock_guard lock(mutex_);
        for (auto it = items_.begin(); it != items_.end(); ++it) {
            if (*it == itemId) { items_.erase(it); return true; }
        }
        return false;
    }

    std::vector<std::uint64_t> items() const {
        std::lock_guard lock(mutex_);
        return items_;
    }

    std::size_t count() const {
        std::lock_guard lock(mutex_);
        return items_.size();
    }

private:
    mutable std::mutex mutex_;
    std::vector<std::uint64_t> items_;
};

} // namespace bs
