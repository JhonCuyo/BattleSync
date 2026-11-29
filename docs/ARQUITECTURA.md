# Arquitectura de BattleSync

## Visión general

BattleSync separa estrictamente el **motor concurrente** de la **interfaz gráfica**. El motor vive en `battlesync_core` y nunca llama a widgets de Qt Widgets. La UI obtiene datos mediante instantáneas inmutables publicadas por `SimulationController`.

```
Qt Widgets (hilo GUI)
   MainWindow ── pantallas (Menú, Configuración, Batalla, Laboratorio, Historial, Ajustes, Resultados, Créditos)
        │  QTimer 40 ms
        ▼
SimulationController ──> GameSession::snapshot() / drainEvents()
        │
        ▼
battlesync_core
   GameSession ── 5 jthreads de héroes + 1 jthread del jefe
        │
        ├── Character / HeroClasses (IA por clase)
        ├── Boss (fases, ataques, vida compartida)
        ├── DamageCalculator / BattleContext
        ├── SharedResources (PotionPool, HealingStation, RewardChest)
        ├── SynchronizationManager / SpinLock / MessageQueue
        ├── ThreadMonitor / StatisticsManager
        ├── ExperimentRunner (laboratorio)
        └── CsvRepository (persistencia)
```

---

## Módulos

| Módulo | Responsabilidad |
|---|---|
| `src/core` | Tipos compartidos, configuración sanitizada, eventos de juego. |
| `src/characters` | `Character` base, cinco clases concretas y fábrica `createHeroes`. |
| `src/combat` | `Boss`, cálculo de daño, interfaz `BattleContext`. |
| `src/inventory` | Inventario y objetos del cofre. |
| `src/synchronization` | Gestor de métricas, spinlock, cola de mensajes y recursos compartidos. |
| `src/messaging` | `EventDispatcher`, fachada sobre `MessageQueue<GameEvent>`. |
| `src/monitoring` | `ThreadMonitor` y `StatisticsManager`. |
| `src/simulation` | `GameSession` (motor) y `SimulationController` (puente con la UI). |
| `src/persistence` | `CsvRepository`: cinco archivos CSV bajo `AppDataLocation`. |
| `src/laboratory` | `ExperimentRunner` (seis experimentos con hilos reales) y `ExperimentWorker` (puente `QThread` cancelable). |
| `src/ui` | Todas las pantallas, escena gráfica y panel técnico. |

---

## Modelo de hilos

`GameSession::start()` crea seis `std::jthread`:

1. Hilos 0–4: `heroLoop(hero, stop)` para Guerrero, Mago, Arquero, Asesino y Sanador.
2. Hilo 5: `bossLoop(stop)`.

Todos esperan en `startBarrier_` (`std::barrier<6>`) para que la batalla arranque sin desfase. Cada hilo registrado en `ThreadMonitor` expone:

- nombre y id,
- estado (`Esperando`, `Ejecutando`, etc.),
- operación actual,
- recurso compartido que está usando,
- milisegundos acumulados en espera,
- número de operaciones.

### Pausa y cancelación

- `pause(bool)` usa `pauseMutex_` + `pauseChanged_` (`condition_variable`). `waitTick()` comprueba la pausa en porciones de 10 ms para reaccionar rápido.
- El reloj de simulación (`currentElapsedMs`) descuenta el tiempo pausado y aplica `speed` (0.25–4.0).
- `stop()` usa `stop_source_` y `request_stop()` en cada jthread, despierta esperas, cierra la estación y hace `join()` antes de cerrar el despachador de eventos.
- `finalizeBattle()` es idempotente: marca la fase `Finalizing`, une los hilos, reparte recompensas con una barrera de cinco reclamadores y solo después cierra la cola de eventos. Así se conservan los eventos `Reward` y la instantánea final es coherente.

### Configuración `passiveHeroes`

`GameConfiguration::passiveHeroes` (por defecto `false`) es un modo de demostración/prueba: los héroes no atacan ni se curan. Permite verificar de forma determinista la ruta de **derrota** y el apagado ordenado de los seis hilos. No se expone en la UI normal.

---

## Flujo de datos hacia la UI

1. Cada hilo publica `GameEvent` en `EventDispatcher` (cola segura con `mutex` + `condition_variable`).
2. `SimulationController` ejecuta en el hilo GUI cada 40 ms:
   - `GameSession::drainEvents(limit)` → `QVector<GameEvent>`;
   - `GameSession::snapshot()` → `GameSnapshot`.
3. Emite señales `snapshotReady` y `eventsReady`.
4. `BattleWidget` actualiza barras, tarjetas, monitor y registro; `GameScene` crea/actualiza sprites y efectos.

Ningún hilo de juego manipula `QWidget`, `QGraphicsItem` ni `QPixmap`.

---

## Laboratorio asíncrono

`LaboratoryWidget` crea un `ExperimentWorker` en un `QThread`. La señal de inicio llama a `ExperimentRunner::run(request, stopToken, progress)` dentro del hilo del trabajador; el progreso y el resultado vuelven a la UI por señales Qt. `requestCancel()` solo invoca `request_stop()` sobre el `stop_source`, sin tocar widgets desde otro hilo. El hilo se detiene y se libera al terminar o al cancelar.

Cada resultado incluye `ExperimentStatus` (`Correcto`, `Inconsistencia esperada`, `Inconsistencia no reproducida`, `Error inesperado`, `Cancelado`), estados reales de cada hilo y el registro de eventos del experimento.

---

## Interfaz y configuración

- `BattleWidget` organiza el monitor y las tablas técnicas en pestañas; las tablas se actualizan in-place desde las instantáneas.
- `GameScene` interpreta `Telegraph`, `Hint` y `Replenish` del motor, muestra daño/curación efectivos y respeta la opción de efectos.
- `fitInView()` mantiene la arena visible al redimensionar la ventana.
- `MainWindow` aplica `QSettings` de resolución, pantalla completa, velocidad y efectos al construir la escena, y guarda un único resultado por partida.

---

## Persistencia

`CsvRepository` crea cinco archivos en `QStandardPaths::AppDataLocation` (o `~/BattleSync` si no hay ruta):

| Archivo | Contenido |
|---|---|
| `partidas.csv` | Una fila por partida; ids repetidos se consolidan conservando el registro más reciente. |
| `personajes.csv` | Cinco filas por partida; al cargar se toma el último bloque de cinco. |
| `estadisticas.csv` | Contadores de sincronización y totales. |
| `eventos.csv` | Hasta 250 eventos por partida. |
| `experimentos.csv` | Configuración, resultado y detalles de cada experimento. |

La escritura usa `QMutex` y `QSaveFile` (reemplazo atómico); el escape CSV maneja comas, comillas y saltos de línea. `lastError()` expone fallos de escritura. Las partidas `Ongoing` y `Cancelled` no se persisten.

---

## Escena gráfica

`GameScene` es un `QGraphicsScene` de 960×540:

- fondo SVG, jefe, estación, pociones y cofre como `QGraphicsPixmapItem`;
- cinco `CharacterSprite` con animación ligera basada en el tiempo de simulación;
- efectos de ataque/habilidad y texto flotante de daño/curación;
- escala del jefe según la fase y pulsación en `Abyss`.

Los recursos SVG se integran mediante `resources/resources.qrc` con alias relativos a `resources/` (`../assets/...`), y el tema oscuro se aplica desde `resources/styles/dark.qss`.
