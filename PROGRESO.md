# PROGRESO DE BATTLESYNC

**Estado actual:** V2.0 en desarrollo. Etapa 1 (núcleo crítico) completada y verificada.  
**Rama activa:** `feature/battlesync-v2-improvements` (local; **sin push ni merge**).  
**Rama base:** `feature/battlesync-complete` (V1 terminada: commits `3147b22` y `1064875`).  
**Directorio:** `C:\Users\USER\BattleSync`.  
**Fecha:** 29/11/2026.

---

## 0. Línea base confirmada (V1.0)

Antes de iniciar V2 se verificó el estado real del proyecto:

- `git status` limpio en `feature/battlesync-complete`.
- Debug: `ctest --test-dir build/Debug --output-on-failure` → **30/30**.
- Release: `ctest --test-dir build-release --output-on-failure` → **30/30**.
- `dist/BattleSync/` generado con `windeployqt --release --no-translations`.
- `scripts/build.ps1` probado en Debug y Release.
- Programa ejecutado y ventana «BattleSync · Concurrent Boss Battle» verificada por UI Automation.
- Sin audio (limitación documentada, no solicitada como prioritaria).

El objetivo de V2 no es rehacer el proyecto, sino corregir, completar y explicar mejor lo que ya existe.

---

## 1. Auditoría inicial de V2

### Problemas críticos detectados
1. `GameSession::attackBoss()` consultaba la vida del jefe antes de aplicar el daño; el evento podía informar un valor distinto del aplicado.
2. La finalización podía publicar una instantánea antes de unir los hilos y antes de repartir recompensas.
3. `HealingStation` permitía entrar después del cierre, podía filtrar permisos y registraba métricas antes de adquirir realmente el bloqueo.
4. Las pociones se concedían aunque la curación fuese rechazada; no había devolución del permiso.
5. `Character::heal()` no distinguía curación solicitada de curación efectiva.
6. El reloj multiplicaba el tiempo total acumulado por la velocidad actual: al cambiar de velocidad, el tiempo podía saltar.
7. `MessageQueue::pop()` no despertaba de forma inmediata ante `stop_token`.

### Problemas importantes detectados
- El modo manual usaba RNG para la habilidad Q, no respetaba bien alcance por clase y podía acumular órdenes durante la pausa.
- El laboratorio ejecutaba los experimentos en el hilo de la interfaz.
- CSV compartía el directorio del usuario con las pruebas y no detectaba errores de escritura.
- `QSettings` se leían pero no se aplicaban.
- UTF-8 dañado en textos (`Â·`, `sincronizaciÃ³n`, `hÃ©roes`, `MÃºtex`, etc.).
- Dos hojas de estilo duplicadas (`styles/dark.qss` y `resources/styles/dark.qss`).

---

## 2. Etapa 1 — Núcleo crítico (COMPLETADA)

### Cambios implementados

| Archivo | Cambio |
|---|---|
| `src/combat/Boss.h/.cpp` | `BossDamageResult` con lectura/escritura/daño efectivo en una sola operación; exceso de daño final ya no se cuenta como conflicto. |
| `src/combat/BattleContext.h` | Contrato de daño y curación devuelve cantidades efectivas; nuevos métodos `heroMaxHp`, `attackRange`, `inAttackRange`. |
| `src/combat/DamageCalculator.h/.cpp` | Alcance de ataque por clase (Warrior 90, Assassin 80, Healer 280, Mage 300, Archer 350). |
| `src/characters/Character.h/.cpp` | `HealResult` atómico; `healDetailed()`; `takeDamage()` contabiliza daño real; ataques manuales con habilidad forzada. |
| `src/characters/HeroClasses.cpp` | IA usa el alcance real de cada clase y la curación efectiva del Sanador. |
| `src/synchronization/SharedResources.cpp` | `PotionPool::release()`, métricas de bloqueo registradas tras adquirir, estación con cierre seguro y `StationPermit` RAII. |
| `src/synchronization/MessageQueue.h` | Espera cancelable con `stop_callback`, `pushCritical`, `reopen`, política de desbordamiento y contadores de descartes/consumo. |
| `src/messaging/EventDispatcher.h` | Los eventos críticos nunca se descartan. |
| `src/monitoring/ThreadMonitor.h` | Reinicio por partida, motivo de espera y acumulación real de milisegundos esperados. |
| `src/monitoring/StatisticsManager.h` | `reset()` para reinicios limpios. |
| `src/core/Types.h/.cpp` | `Outcome::Cancelled`, `BattlePhase`, `ExperimentStatus`, tipos `Telegraph`/`Hint`/`Replenish`, nombres para UI/CSV. |
| `src/simulation/GameSession.h/.cpp` | Reloj monotónico por velocidad, ciclo de vida explícito, `finalizeBattle()`, daño efectivo, pociones devueltas, curación efectiva, reparto de recompensas tras unir hilos, aviso de AoE y daño por posición, cola de comandos con prioridad y vetos en pausa. |
| `src/simulation/SimulationController.cpp` | Cierra la partida antes de publicar la instantánea final; drena todos los lotes de eventos; notifica cancelaciones. |
| `src/persistence/CsvRepository.h/.cpp` | Constructor aislado para pruebas, escritura atómica con `QSaveFile`, `lastError()`, `saveMatch`/`saveExperiment` con resultado booleano, `Cancelado` como resultado no persistible. |
| `src/ui/MainWindow.cpp` | UTF-8 corregido, versión 2.0, guardado único (`resultSaved_`) y cancelación excluida de resultados. |

### Verificación de la etapa 1

```powershell
$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
cmake --build build/Debug -j 4
ctest --test-dir build/Debug --output-on-failure
```

Resultado: compilación correcta y **30/30 pruebas V1** en 24,23 s.  
No se han añadido aún las pruebas específicas de V2.

---

## 3. Etapas pendientes

### Etapa 2 — Concurrencia y laboratorio
- Pasar los seis experimentos a un trabajador `QThread` cancelable con progreso real.
- Añadir estados de hilo reales al resultado del laboratorio y a la tabla de la UI.
- Corregir UTF-8 de `ExperimentRunner.cpp` y consolidar estilos duplicados.

### Etapa 3 — Interfaz y configuración
- Panel técnico con pestañas y tablas actualizables sin reconstruir.
- `QGraphicsView` ajustable, sprites/efectos y avisos de área.
- Aplicar `QSettings` (resolución, pantalla completa, velocidad y efectos).
- Verificar foco de teclado y botones de combate manual.

### Etapa 4 — Pruebas y distribución
- Ampliar `tests/test_battlesync.cpp` con casos V2 (reloj, daño efectivo, finalización, estación, pociones, cola, CSV aislado, laboratorio).
- Repetir CTest en Debug y Release.
- Regenerar `dist/BattleSync/` y verificar ejecución real.
- Actualizar `README.md`, `docs/*.md` y crear `docs/MEJORAS_V2.md`.
- Commits locales descriptivos. **Sin push ni merge.**

---

## 4. Estado de compilación y artefactos

### Debug
- Generador: MinGW Makefiles.
- Ejecutable: `build/Debug/bin/BattleSync.exe`.
- Tests: `build/Debug/battlesync_tests.exe`.
- Biblioteca: `build/Debug/libbattlesync_core.a`.

### Release
- Generador: Ninja.
- Pendiente de recompilación con los cambios V2.

### Distribución
- `dist/BattleSync/` contiene actualmente V1. Debe regenerarse al final de V2.

---

## 5. Convenciones de trabajo

- Usar Qt `C:\Qt\6.12.0\mingw_64`.
- Usar MinGW `C:\Qt\Tools\mingw1310_64\bin\g++.exe`.
- No usar el compilador de Strawberry Perl.
- No inventar datos, resultados ni funcionalidad.
- No eliminar el historial ni datos personales del usuario.
- No hacer push ni merge sin autorización.
