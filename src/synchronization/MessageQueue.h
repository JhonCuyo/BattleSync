#pragma once
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <stop_token>
#include <utility>
#include <vector>

namespace bs {

// Cola segura entre hilos (paso de mensajes). Productores y consumidores
// nunca comparten memoria sin protección; el cierre ordenado despierta a
// todos los consumidores mediante notify_all().
template <typename T>
class MessageQueue {
public:
    explicit MessageQueue(std::size_t capacity = 2048) : capacity_(capacity) {}

    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;

    bool push(T value) {
        {
            std::unique_lock lock(mutex_);
            if (closed_) return false;
            if (queue_.size() >= capacity_) {
                queue_.pop_front();  // política de descarte del mensaje más antiguo
                ++dropped_;
            }
            queue_.push_back(std::move(value));
        }
        notEmpty_.notify_one();
        return true;
    }

    // Espera cancelable: permite detener la partida aunque no haya mensajes.
    bool pop(T& out, std::stop_token stop) {
        std::unique_lock lock(mutex_);
        notEmpty_.wait(lock, [&] { return !queue_.empty() || closed_ || stop.stop_requested(); });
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

    void close() {
        {
            std::lock_guard lock(mutex_);
            closed_ = true;
        }
        notEmpty_.notify_all();
    }

    bool isClosed() const { std::lock_guard lock(mutex_); return closed_; }

private:
    mutable std::mutex mutex_;
    std::condition_variable notEmpty_;
    std::deque<T> queue_;
    std::size_t capacity_;
    std::size_t dropped_ = 0;
    unsigned long long consumed_ = 0;
    bool closed_ = false;
};

} // namespace bs
