# Sincronización en BattleSync

El proyecto demuestra seis mecanismos clásicos de sincronización. Todos se ejecutan con hilos reales. La comparación «sin sincronización» **no produce carreras de datos sobre variables ordinarias**: simula el intercalado con lecturas/escrituras atómicas separadas y pequeñas pausas controladas, para que la demo sea determinista y segura.

---

## 1. Mútex

**Dónde:** `Boss::applyDamage` (modo sincronizado), `Character::takeDamage`/`heal`, `RewardChest`, `CsvRepository`.

```cpp
std::lock_guard lock(hpMutex_);
hp_ = std::max(0, hp_ - amount);
sync_.noteLockAcquired();
sync_.noteCriticalSection();
sync_.noteLockReleased();
```

**Experimento 1 — actualización perdida:** dos hilos descuentan 30 y 40 de 100 HP. Con `std::mutex` el resultado es 30 HP; sin exclusión mutua, ambos leen 100 y una escritura se pierde.

**Métrica:** `lockAcquisitions`, `lockReleases`, `criticalSections`.

---

## 2. Semáforos

**Dónde:** `HealingStation::acquire/release` con `std::counting_semaphore<4>`.

- `acquire(stopToken, heroId)` bloquea si la estación está llena.
- `release(heroId)` devuelve el permiso.
- `shutdown()` libera las esperas pendientes durante el apagado.
- El monitor registra `beginWait`/`endWait` para medir tiempo en cola.

**Experimento 2 — estación de curación:** varios visitantes compiten por `capacity` permisos. Se verifica que la ocupación máxima nunca excede la capacidad y que todos son admitidos.

---

## 3. Monitores

**Dónde:** `PotionPool` (`mutex` + `condition_variable`), `HealingStation`, `GameSession::pause`.

```cpp
changed.wait(lock, [&] { return available > 0; });
```

El predicado evita despertares espurios. `notify_all()` despierta a todos cuando se reponen pociones.

**Experimento 3 — espera y notificación:** los hilos esperan dentro del monitor hasta que hay recurso; el repositor principal añade +3 y notifica. Se cuenta cuántos consumieron.

---

## 4. Spinlocks

**Dónde:** `SpinLock` (`std::atomic_flag`) y `SpinGuard`, usables desde `BattleContext`/experimentos.

```cpp
while (!spin.try_lock()) { std::this_thread::yield(); }
++contador;
spin.unlock();
```

`SpinLock::spins()` contabiliza la contención. Se compara con `std::mutex` en igual carga.

**Experimento 4:** `workers × iterations` incrementos exactos con spinlock y con mútex; se muestra tiempo total, medio y acumulado esperando el bloqueo.

---

## 5. Paso de mensajes

**Dónde:** `MessageQueue<T>` y `EventDispatcher`.

- `push()` encola con límite de capacidad; si se llena descarta el mensaje más antiguo y aumenta `dropped()`.
- `pop(out, stopToken)` espera de forma cancelable.
- `drain(limit, out)` extrae hasta `limit` mensajes preservando FIFO.
- `close()` despierta a todos los consumidores para un cierre ordenado.

**Uso en el jefe:** los eventos de combate se publican en la cola; la UI los drena desde el hilo GUI. En modo manual, los comandos del jugador se guardan en una cola protegida por `commandMutex_`.

**Experimento 5:** varios productores envían mensajes; un consumidor los procesa hasta `close()`. Se verifica `procesados == enviados` y cola vacía.

---

## 6. Operaciones atómicas

**Dónde:** contadores de `SynchronizationManager`, `Character::potions_`, `rewardClaimed_` (`std::atomic_flag`), fases de `Boss` (`compare_exchange`), `elapsedCacheMs_`.

**Experimento 6:** `fetch_add` frente a `load()` + pausa + `store()`. Aunque ambas lecturas/escrituras son atómicas, la operación compuesta no lo es y pierde incrementos bajo contención.

---

## Tabla de experimentos

| # | Mecanismo | Resultado esperado (sincronizado) | Archivo |
|---|---|---|---|
| 1 | Mútex | 30 HP | `ExperimentRunner::mutexExperiment` |
| 2 | Semáforos | Ocupación ≤ capacidad, todos admitidos | `ExperimentRunner::semaphoreExperiment` |
| 3 | Monitores | Todas las peticiones consumidas | `ExperimentRunner::monitorExperiment` |
| 4 | Spinlocks | Incrementos exactos | `ExperimentRunner::spinLockExperiment` |
| 5 | Paso de mensajes | Procesados = enviados, pendientes 0 | `ExperimentRunner::messageQueueExperiment` |
| 6 | Atómicos | `workers × increments` | `ExperimentRunner::atomicExperiment` |

Cada resultado se guarda en `experimentos.csv` con configuración, mecanismo, referencia de código y detalles.

---

## Monitor en tiempo real

El panel técnico muestra cada 200 ms (cada 5 ticks del controlador):

- hilo, nombre, estado, operación, recurso, espera y contador de operaciones;
- pociones disponibles/bloqueos;
- estación ocupada/capacidad/esperando/bloqueos;
- cofre abierto/objetos/entregados/bloqueos;
- bloqueos adquiridos/liberados;
- mensajes publicados/procesados;
- secciones críticas y conflictos lógicos;
- hilos activos/esperando/finalizados;
- daño/curación totales.

Estos datos salen de `GameSnapshot`, que el motor construye con cargas atómicas y copias bajo bloqueo donde hace falta.
