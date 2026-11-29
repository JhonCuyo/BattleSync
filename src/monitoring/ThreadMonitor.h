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
        r.state = QStringLiteral("Iniciado");
        r.operation = QStringLiteral("Esperando barrera de inicio");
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

    void beginWait(int id) {
        std::lock_guard lock(mutex_);
        records_[id].waitStart = std::chrono::steady_clock::now();
        records_[id].state = QStringLiteral("Esperando");
    }

    void endWait(int id) {
        std::lock_guard lock(mutex_);
        records_[id].waitStart = std::chrono::steady_clock::time_point{};
        records_[id].state = QStringLiteral("Ejecutando");
    }

    void completeOperation(int id) {
        std::lock_guard lock(mutex_);
        ++records_[id].operations;
    }

    void finish(int id) {
        std::lock_guard lock(mutex_);
        records_[id].finished = true;
        records_[id].state = QStringLiteral("Finalizado");
        records_[id].operation = QStringLiteral("Hilo terminado");
        records_[id].resource.clear();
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
            if (r.waitStart != std::chrono::steady_clock::time_point{}) {
                s.waitMs = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                now - r.waitStart).count());
            }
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
        unsigned long long operations = 0;
        bool finished = false;
    };
    mutable std::mutex mutex_;
    std::unordered_map<int, Record> records_;
};

} // namespace bs
