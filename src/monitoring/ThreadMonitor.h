#pragma once
#include "Types.h"
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>

namespace bs {

// Monitor de hilos: registra estado real, operación, recurso y esperas.
// Todas las escrituras son breves y protegidas; las lecturas de la UI toman
// una instantánea agrupada (no bloquean el combate).
class ThreadMonitor {
public:
    void registerThread(int id, const QString& name) {
        std::lock_guard lock(mutex_);
        Record& r = records_[id];
        r.id = id;
        r.name = name;
        r.state = QStringLiteral("Preparando");
        r.operation = QStringLiteral("Esperando barrera de inicio");
    }

    // Reinicia un registro para una nueva partida conservando su nombre.
    void resetThread(int id) {
        std::lock_guard lock(mutex_);
        Record& r = records_[id];
        r.state = QStringLiteral("Preparando");
        r.operation = QStringLiteral("Esperando barrera de inicio");
        r.resource.clear();
        r.waitStart = std::chrono::steady_clock::time_point{};
        r.waitMsAccum = 0;
        r.operations = 0;
        r.finished = false;
    }

    void setOperation(int id, const QString& operation) {
        std::lock_guard lock(mutex_);
        records_[id].operation = operation;
    }

    void setState(int id, const QString& state) {
        std::lock_guard lock(mutex_);
        records_[id].state = state;
    }

    void setResource(int id, const QString& resource) {
        std::lock_guard lock(mutex_);
        records_[id].resource = resource;
    }

    void beginWait(int id, const QString& reason = QStringLiteral("Esperando")) {
        std::lock_guard lock(mutex_);
        Record& r = records_[id];
        r.waitStart = std::chrono::steady_clock::now();
        r.state = reason;
    }

    void endWait(int id) {
        std::lock_guard lock(mutex_);
        Record& r = records_[id];
        if (r.waitStart != std::chrono::steady_clock::time_point{}) {
            r.waitMsAccum += static_cast<long long>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - r.waitStart).count());
        }
        r.waitStart = std::chrono::steady_clock::time_point{};
        r.state = QStringLiteral("Ejecutando");
    }

    void completeOperation(int id) {
        std::lock_guard lock(mutex_);
        ++records_[id].operations;
    }

    void finish(int id) {
        std::lock_guard lock(mutex_);
        Record& r = records_[id];
        if (r.waitStart != std::chrono::steady_clock::time_point{}) {
            r.waitMsAccum += static_cast<long long>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - r.waitStart).count());
            r.waitStart = std::chrono::steady_clock::time_point{};
        }
        r.finished = true;
        r.state = QStringLiteral("Finalizado");
        r.operation = QStringLiteral("Hilo terminado");
        r.resource.clear();
    }

    std::vector<ThreadRecordSnapshot> snapshot() const {
        std::vector<ThreadRecordSnapshot> out;
        const auto now = std::chrono::steady_clock::now();
        std::lock_guard lock(mutex_);
        out.reserve(records_.size());
        for (const auto& [id, r] : records_) {
            ThreadRecordSnapshot s;
            s.id = id;
            s.name = r.name;
            s.state = r.state;
            s.operation = r.operation;
            s.resource = r.resource;
            s.operations = r.operations;
            s.finished = r.finished;
            long long waitMs = r.waitMsAccum;
            if (r.waitStart != std::chrono::steady_clock::time_point{}) {
                waitMs += std::chrono::duration_cast<std::chrono::milliseconds>(
                              now - r.waitStart).count();
            }
            s.waitMs = static_cast<int>(waitMs);
            Q_UNUSED(id);
            out.push_back(std::move(s));
        }
        return out;
    }

private:
    struct Record {
        int id = 0;
        QString name;
        QString state;
        QString operation;
        QString resource;
        std::chrono::steady_clock::time_point waitStart{};
        long long waitMsAccum = 0;
        unsigned long long operations = 0;
        bool finished = false;
    };
    mutable std::mutex mutex_;
    std::unordered_map<int, Record> records_;
};

} // namespace bs
