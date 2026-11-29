#pragma once
#include "GameEvent.h"
#include "MessageQueue.h"
#include "SynchronizationManager.h"
#include <atomic>
#include <vector>

namespace bs {

// Paso de mensajes: productores (hilos de héroes/jefe) publican eventos;
// el consumidor es el hilo principal de Qt mediante SimulationController.
class EventDispatcher {
public:
    explicit EventDispatcher(SynchronizationManager& sync) : sync_(sync) {}

    void publish(GameEvent event) {
        event.id = nextId_.fetch_add(1, std::memory_order_relaxed) + 1;
        const bool critical = event.isCritical();
        const bool published = critical ? queue_.pushCritical(std::move(event))
                                        : queue_.push(std::move(event));
        if (published) sync_.noteMessagePublished();
    }

    std::vector<GameEvent> drain(std::size_t limit = 256) {
        std::vector<GameEvent> out;
        const auto n = queue_.drain(limit, out);
        for (std::size_t i = 0; i < n; ++i) sync_.noteMessageProcessed();
        return out;
    }

    std::size_t pending() const { return queue_.size(); }
    unsigned long long dropped() const { return queue_.dropped(); }
    void close() { queue_.close(); }
    void reopen() { queue_.reopen(); }

private:
    MessageQueue<GameEvent> queue_{2048};
    SynchronizationManager& sync_;
    std::atomic<std::uint64_t> nextId_{0};
};

} // namespace bs
