#pragma once
#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <stop_token>
#include <utility>
#include <vector>

namespace bs {

enum class QueueOverflowPolicy {
    DropOldest,  // eventos visuales prescindibles
    RejectNew,   // notifica al productor con false
    Block        // contrapresión: el productor espera a que haya hueco
};

// Cola segura entre hilos (paso de mensajes). La espera de los consumidores
// es cancelable: un stop_callback despierta la condition_variable_any cuando
// se solicita la detención, aunque no lleguen mensajes.
template <typename T>
class MessageQueue {
public:
    explicit MessageQueue(std::size_t capacity = 2048,
                          QueueOverflowPolicy policy = QueueOverflowPolicy::DropOldest)
        : capacity_(std::max<std::size_t>(1, capacity)), policy_(policy) {}

    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;

    bool push(T value) {
        {
            std::unique_lock lock(mutex_);
            if (policy_ == QueueOverflowPolicy::Block) {
                notEmpty_.wait(lock, [this] { return closed_ || queue_.size() < capacity_; });
            }
            if (closed_) return false;
            if (queue_.size() >= capacity_) {
                switch (policy_) {
                case QueueOverflowPolicy::DropOldest:
                    queue_.pop_front();
                    ++dropped_;
                    break;
                case QueueOverflowPolicy::RejectNew:
                    ++dropped_;
                    return false;
                case QueueOverflowPolicy::Block:
                    break;
                }
            }
            queue_.push_back(std::move(value));
        }
        notEmpty_.notify_one();
        return true;
    }

    // Los eventos críticos (victoria, derrota, recompensas, conflictos)
    // nunca se descartan: la cola crece temporalmente para conservarlos.
    bool pushCritical(T value) {
        {
            std::lock_guard lock(mutex_);
            if (closed_) return false;
            queue_.push_back(std::move(value));
        }
        notEmpty_.notify_all();
        return true;
    }

    bool pop(T& out, std::stop_token stop) {
        std::stop_callback wake(stop, [this] { notEmpty_.notify_all(); });
        std::unique_lock lock(mutex_);
        notEmpty_.wait(lock, [&] {
            return !queue_.empty() || closed_ || stop.stop_requested();
        });
        if (queue_.empty()) return false;
        out = std::move(queue_.front());
        queue_.pop_front();
        ++consumed_;
        return true;
    }

    bool tryPop(T& out) {
        std::lock_guard lock(mutex_);
        if (queue_.empty()) return false;
        out = std::move(queue_.front());
        queue_.pop_front();
        ++consumed_;
        return true;
    }

    std::size_t drain(std::size_t limit, std::vector<T>& out) {
        std::lock_guard lock(mutex_);
        std::size_t n = 0;
        while (!queue_.empty() && n < limit) {
            out.push_back(std::move(queue_.front()));
            queue_.pop_front();
            ++consumed_;
            ++n;
        }
        return n;
    }

    std::size_t size() const { std::lock_guard lock(mutex_); return queue_.size(); }
    std::size_t capacity() const { return capacity_; }
    unsigned long long dropped() const { std::lock_guard lock(mutex_); return dropped_; }
    unsigned long long consumed() const { std::lock_guard lock(mutex_); return consumed_; }
    QueueOverflowPolicy policy() const { return policy_; }

    void close() {
        {
            std::lock_guard lock(mutex_);
            closed_ = true;
        }
        notEmpty_.notify_all();
    }

    bool isClosed() const { std::lock_guard lock(mutex_); return closed_; }

    // Permite reutilizar la cola en una nueva partida (el Monitor de hilos y
    // la interfaz conservan la misma instancia de EventDispatcher).
    void reopen() {
        {
            std::lock_guard lock(mutex_);
            closed_ = false;
        }
        notEmpty_.notify_all();
    }

private:
    mutable std::mutex mutex_;
    std::condition_variable_any notEmpty_;
    std::deque<T> queue_;
    std::size_t capacity_;
    QueueOverflowPolicy policy_;
    unsigned long long dropped_ = 0;
    unsigned long long consumed_ = 0;
    bool closed_ = false;
};

} // namespace bs
