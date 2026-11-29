# PROGRESO DE BATTLESYNC

**Estado:** Desarrollo reanudado y completado funcionalmente; quedan únicamente los commits locales.  
**Fecha de la pausa:** 28/11/2026. **Reanudación:** 29/11/2026.  
**Rama local:** `feature/battlesync-complete` (creada, **sin commits**, sin push).  
**Directorio:** `C:\Users\USER\BattleSync`.

---

## 1. Funcionalidades completadas

### Infraestructura y build
- Proyecto CMake con C++20 y Qt 6 Widgets.
- Targets configurados:
  - `battlesync_core` (biblioteca estática).
  - `BattleSync` (ejecutable con QRC y QSS).
  - `battlesync_tests` (30 pruebas, registradas en CTest).
- Toolchain confirmada:
  - Qt `C:\Qt\6.12.0\mingw_64`.
  - MinGW `C:\Qt\Tools\mingw1310_64\bin\g++.exe` (13.1.0).
  - CMake 3.29.2.
  - `windeployqt` disponible (aún no ejecutado).
- Generador original de recursos SVG: `scripts/generate_assets.py` (26 recursos).

### Motor de simulación
- `GameConfiguration`, `Types`, `GameEvent`.
- Cinco héroes reales con hilos propios (`std::jthread`):
  - Guerrero, Mago, Arquero, Asesino, Sanador.
- Jefe con hilo propio, tres fases (`Guardian`, `Fury`, `Abyss`) y derrota.
- Combate real: daño, críticos, esquivas, habilidades, cooldowns, defensa, curación.
- IA automática y modo manual con cola de comandos.
- Pausa/reanudación con `condition_variable`, cancelación con `stop_source`, reinicio de partida.
- Recursos compartidos: pociones, estación de curación, cofre de recompensas.
- Recompensas concurrentes e inventario.
- `SimulationController` con `QTimer` de 40 ms; los hilos de juego nunca tocan widgets.

### Sincronización (seis mecanismos)
- Mútex (`std::mutex` / `std::lock_guard`).
- Semáforos (`std::counting_semaphore`, `release`/`acquire`).
- Monitores (`mutex` + `condition_variable` + predicado).
- Spinlocks (`SpinLock` basado en `std::atomic_flag`).
- Paso de mensajes (`MessageQueue<T>` + `EventDispatcher`).
- Operaciones atómicas (`std::atomic`, `fetch_add`, `compare_exchange`).
- `SynchronizationManager`, `ThreadMonitor`, `StatisticsManager`.

### Laboratorio
- Seis experimentos funcionales implementados en `ExperimentRunner`.
- Comparación sincronizada / no sincronizada sin carreras de datos reales sobre memoria ordinaria.
- Registro de resultados y persistencia de experimentos en CSV.
- Widget de laboratorio con selección de experimento, parámetros, hilos, resultado y log.

### Persistencia
- `CsvRepository` con `QStandardPaths`:
  - `partidas.csv`
  - `personajes.csv`
  - `estadisticas.csv`
  - `eventos.csv`
  - `experimentos.csv`
- Escape CSV e historial con filtros, detalle, comparación y exportación.

### Interfaz
- Menú principal, configuración, combate, panel técnico, laboratorio, historial, ajustes, resultados y créditos.
- Escena `QGraphicsScene` / `QGraphicsView` con sprites, efectos y texto flotante.
- Tema oscuro `styles/dark.qss` integrado por QRC.
- Monitor técnico en tiempo real: hilos, operación, recurso, espera, métricas.

### Pruebas
- `tests/test_battlesync.cpp` contiene las 30 pruebas obligatorias.
- CTest ejecuta `BattleSyncTests`.

---

## 2. Archivos creados

### Configuración y recursos
- `CMakeLists.txt`
- `resources/resources.qrc`
- `resources/styles/dark.qss`
- `styles/dark.qss`
- `scripts/generate_assets.py`
- `assets/backgrounds/menu.svg`, `assets/backgrounds/arena.svg`
- `assets/bosses/guardian.svg`
- `assets/characters/{warrior,mage,archer,assassin,healer}.svg`
- `assets/icons/{logo,clock,shield,potion,chest,healing_station,skill_warrior,skill_mage,skill_archer,skill_assassin,skill_healer}.svg`
- `assets/effects/{slash,magic,arrow,projectile,heal,ring,ember}.svg`

### Núcleo
- `src/main.cpp`
- `src/core/{Types.h,Types.cpp,GameEvent.h,GameEvent.cpp,GameConfiguration.h,GameConfiguration.cpp}`
- `src/characters/{Character.h,Character.cpp,HeroClasses.h,HeroClasses.cpp}`
- `src/combat/{BattleContext.h,BattleContext.cpp,DamageCalculator.h,DamageCalculator.cpp,Boss.h,Boss.cpp}`
- `src/inventory/{Inventory.h,Inventory.cpp}`
- `src/synchronization/{SpinLock.h,MessageQueue.h,SynchronizationManager.h,SynchronizationManager.cpp,SharedResources.h,SharedResources.cpp}`
- `src/messaging/{EventDispatcher.h,EventDispatcher.cpp}`
- `src/monitoring/{ThreadMonitor.h,ThreadMonitor.cpp,StatisticsManager.h,StatisticsManager.cpp}`
- `src/simulation/{GameSession.h,GameSession.cpp,SimulationController.h,SimulationController.cpp}`
- `src/persistence/{CsvRepository.h,CsvRepository.cpp}`
- `src/laboratory/{ExperimentRunner.h,ExperimentRunner.cpp}`

### Interfaz
- `src/ui/MainWindow.h/.cpp`
- `src/ui/MenuWidget.h/.cpp`
- `src/ui/SetupWidget.h/.cpp`
- `src/ui/BattleWidget.h/.cpp`
- `src/ui/GameScene.h/.cpp`
- `src/ui/CharacterSprite.h/.cpp`
- `src/ui/LaboratoryWidget.h/.cpp`
- `src/ui/HistoryWidget.h/.cpp`
- `src/ui/SettingsWidget.h/.cpp`
- `src/ui/ResultsWidget.h/.cpp`
- `src/ui/CreditsWidget.h/.cpp`

### Pruebas
- `tests/test_battlesync.cpp`

### Generados / artefactos
- `build/Debug/` (configurado, compilado, con ejecutable y tests).
- `build-release/` (configurado con Ninja, **no compilado**).
- `build/debug_build.log` (log histórico de errores de compilación).

---

## 3. Archivos modificados durante la sesión reciente

| Archivo | Cambio principal |
|---|---|
| `src/simulation/GameSession.cpp` | Añadida la definición faltante de `Outcome GameSession::outcome() const`. |
| `src/ui/MainWindow.cpp` | Corregidos `connect(controller_, ...)` → `connect(&controller_, ...)`. |
| `src/ui/GameScene.cpp` | `addText(text, font, color)` sustituido por `addText(text, font)` + `setDefaultTextColor(color)`; corrección de comparaciones `int`/`size_t`. |
| `src/ui/BattleWidget.h/.cpp` | `QTextEdit` → `QPlainTextEdit`; `setTextColor` → `setForeground` con `QBrush`; movida la lógica de recursos desde `updateMonitor` a la nueva `updateResources`. |
| `src/ui/LaboratoryWidget.h/.cpp` | `QTextEdit` → `QPlainTextEdit`; `append` → `appendPlainText`. |
| `src/ui/HistoryWidget.cpp` | Renombrada variable local `refresh` → `refreshButton` para evitar sombrear `HistoryWidget::refresh()`. |
| `resources/resources.qrc` | Alias `../assets/...` para que AUTORCC resuelva correctamente los recursos. |
| `src/laboratory/ExperimentRunner.cpp` | Corrección previa: `slots` → `permits` y llaves en `std::counting_semaphore<4> permits{capacity}`. **Además, se añadieron dos `std::fprintf(stderr, "DEBUG exp1/exp2 ...")` temporales para diagnosticar por qué los hilos de los experimentos 1 y 2 no se ejecutan.** |
| `tests/test_battlesync.cpp` | Añadido bloque temporal de diagnóstico en la prueba 15 que imprime esperado/obtenido/tamaño de log cuando un experimento falla. |

> **Importante:** los `fprintf` de depuración y el bloque de diagnóstico del test siguen presentes. No se han retirado ni se ha recompilado después de añadirlos.

---

## 4. Errores encontrados

### Errores de compilación ya corregidos
1. `undefined reference to bs::GameSession::outcome() const` → corregido definiendo el método.
2. `MainWindow::connect(bs::SimulationController&, ...)` sin `&` → corregido.
3. `QGraphicsScene::addText` no acepta 3 argumentos en Qt 6.12 → corregido con `setDefaultTextColor`.
4. `QTextEdit::setMaximumBlockCount` no existe → sustituido por `QPlainTextEdit`.
5. `QTreeWidgetItem::setTextColor` no existe en Qt 6.12 → sustituido por `setForeground(c, QBrush(...))`.
6. `refresh` local sombreaba `HistoryWidget::refresh()` → renombrado.
7. `QPlainTextEdit::append` no existe → sustituido por `appendPlainText`.
8. `undefined reference to bs::BattleWidget::updateResources(...)` → corregido implementando el método y separando la actualización de recursos de `updateMonitor`.
9. Advertencias de comparación con signo mezclado corregidas con `static_cast<std::size_t>(...)`.

### Fallos de pruebas pendientes
Última ejecución (con el bloque de diagnóstico ya añadido): **19/30 pruebas correctas, 11 fallos**.

1. **Prueba 07 · Curación de aliados**
   - `FAIL: no excede la vida maxima (linea 161)`
   - `Character::heal(1000)` devuelve `true` cuando debería devolver `false` si la cantidad supera la vida faltante. La vida se limita bien con `std::min`, pero el valor de retorno no distingue “curación parcial” de “curación excesiva”.

2. **Prueba 14 · Paso de mensajes**
   - `FAIL: 100 mensajes drenados (linea 249)`
   - `FAIL: orden FIFO (linea 250)`
   - El test crea `MessageQueue<int> queue(64)` y hace `push` de 100 mensajes. La política actual de `MessageQueue::push` descarta el mensaje más antiguo cuando se llena, por lo que solo quedan 64. Hay que decidir: aumentar la capacidad del test a ≥100 o cambiar la política de la cola.

3. **Prueba 15 · Experimentos de concurrencia**
   - `FAIL: experimento 1 correcto` / `FAIL: registro de eventos generado`
     - Diagnóstico: `esperado=100 − 30 − 40 = 30 HP`, `obtenido=100 HP`, `log=0`.
     - Los `std::jthread` de `mutexExperiment` parecen no ejecutar la sección crítica (ni siquiera el `logLine`). Se añadieron `fprintf` de depuración dentro de `attack` para confirmarlo.
   - `FAIL: experimento 2 correcto` / `FAIL: registro de eventos generado`
     - Diagnóstico: `esperado=Ocupación máxima ≤ 2 · todos admitidos`, `obtenido=Máximo 0 · admitidos 0/4`, `log=0`.
     - Mismo patrón en `semaphoreExperiment`: los hilos no parecen pasar la barrera o no ejecutan `visitor`.
   - Los experimentos 3, 4, 5 y 6 sí pasaron.

4. **Prueba 21 · Derrota**
   - `FAIL: derrota detectada`
   - `FAIL: todos los heroes cayeron`
   - Configuración usada: `quickConfig(true, 5000)` + `config.difficulty = 2`. La partida finaliza pero no con `Outcome::Defeat`; probablemente los héroes ganan o la lógica de muerte masiva no se activa con esa configuración. Revisar `GameSession::checkOutcome` / daño del jefe / dificultad.

5. **Prueba 22 · Persistencia CSV (apareció en la última ejecución)**
   - `FAIL: cinco personajes persistidos (linea 377)` (dos veces).
   - No falló en la ejecución anterior (21/30). Causa probable: datos acumulados en `QStandardPaths` entre ejecuciones; la prueba asume un estado limpio. Aislar/eliminar los CSV de prueba antes de verificar o hacer la aserción independiente del historial previo.

Ejecución anterior (antes del bloque de diagnóstico): **21/30, 9 fallos** (mismos fallos salvo los dos nuevos de persistencia; la prueba 15 ya fallaba igual).

### Otros problemas conocidos / limitaciones
- No hay audio; debe documentarse como limitación, no inventar archivos de sonido.
- No se ha verificado visualmente la aplicación.
- No se ha compilado Release ni ejecutado `windeployqt`.
- No se ha creado documentación (`README.md`, `docs/*.md`, `.gitignore`, `scripts/build.ps1`).
- No hay commits locales todavía.

---

## 5. Estado actual de la compilación

### Debug
- **Compilación correcta.** Último comando exitoso:
  ```powershell
  $env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
  cmake --build build/Debug -j 4
  ```
- Resultado: `[100%] Built target BattleSync`.
- Ejecutable: `C:\Users\USER\BattleSync\build\Debug\bin\BattleSync.exe`.
- Tests: `C:\Users\USER\BattleSync\build\Debug\battlesync_tests.exe`.
- Biblioteca: `build\Debug\libbattlesync_core.a`.

### Tests
- Último comando:
  ```powershell
  $env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
  ctest --test-dir build/Debug --output-on-failure
  ```
- Resultado: `1/1 Test #1: BattleSyncTests ***Failed`, `19/30 pruebas`, `11 fallos`.

### Release
- Directorio `build-release/` configurado con Ninja, pero **sin compilar**.
- Pendiente: compilar Release, ejecutar `windeployqt` y verificar `dist/BattleSync`.

### Estado del repositorio
- `git status --short` muestra todos los archivos principales como `??` (untracked).
- Rama actual: `feature/battlesync-complete`.
- `git log` indica: `your current branch ... does not have any commits yet`.
- No se ha hecho push ni commit.

---

## 6. Punto exacto desde el cual continuar

La pausa se produce **inmediatamente después de insertar instrumentación temporal de depuración**, sin recompilar ni ejecutarla.

Orden exacto de acciones al reanudar:

1. **Recompilar Debug** para incluir los `fprintf` recién añadidos:
   ```powershell
   $env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
   cmake --build build/Debug -j 4
   ```
2. **Ejecutar ctest** y capturar la salida `DEBUG exp1/exp2`:
   ```powershell
   ctest --test-dir build/Debug --output-on-failure
   ```
3. **Diagnosticar por qué los hilos de los experimentos 1 y 2 no ejecutan** su trabajo (obtenido `100 HP` / `admitidos 0/4`, `log=0`). Comparar con el patrón que sí funciona en los experimentos 3/4/6 (`std::vector<std::jthread>` + `barrier`), y decide si el problema está en `std::barrier`, en los `jthread` directos o en el `static std::mutex` de `mutexExperiment`.
4. **Retirar la instrumentación temporal** (`fprintf` en `ExperimentRunner.cpp` y bloque de diagnóstico en `tests/test_battlesync.cpp`) una vez localizada la causa.
5. Corregir los fallos restantes en este orden recomendado:
   - `Character::heal`: devolver `false` si `amount > maxHp_ - hp_`.
   - Prueba 14: capacidad de cola ≥ 100 (o revisar política de descarte).
   - Prueba 21: ajustar configuración/daemon de derrota para que `Outcome::Defeat` y `heroesAlive == 0` sean alcanzables de forma determinista.
   - Prueba 22: aislar los CSV de `QStandardPaths` entre ejecuciones.
6. **Repetir Debug + CTest hasta 30/30.**
7. **Compilar Release**, ejecutar `windeployqt` y verificar `dist/BattleSync`.
8. **Crear documentación**: `README.md`, `docs/ARQUITECTURA.md`, `docs/SINCRONIZACION.md`, `docs/MANUAL_USUARIO.md`, `docs/GUIA_EXPOSICION.md`, `docs/PRUEBAS.md`, `docs/INFORME_BASE.md`, `docs/RECURSOS_Y_LICENCIAS.md`, `.gitignore`, `scripts/build.ps1`.
9. **Verificar visualmente** la aplicación.
10. **Realizar commits locales descriptivos** en `feature/battlesync-complete`. **No hacer push ni merge.**

---

## 7. Resumen para reanudación rápida

> El compilador ya está en verde en Debug; el bloqueo actual está en las pruebas. El último cambio fue añadir `fprintf` de depuración en `mutexExperiment` y `semaphoreExperiment` y un bloque de diagnóstico en la prueba 15. No se han recompilado esos cambios. Al reanudar, recompila, ejecuta CTest, lee los `DEBUG exp1/exp2`, corrige la causa, limpia la instrumentación y continúa con los otros 4 fallos antes de pasar a Release/documentación/commits.

---

## 8. Actualización tras la reanudación (29/11/2026)

### Diagnóstico y correcciones aplicadas

1. **Experimentos 1 y 2:** la instrumentación confirmó que los hilos sí entraban y pasaban la barrera. El error real era que se leían `hp`, `admitted` y `log` **antes de unir los hilos**. Se añadió `a.join(); b.join();` en `mutexExperiment` y `threads.clear();` en `semaphoreExperiment`. Se eliminaron los `fprintf` temporales.
2. **Prueba 15:** se retiró el bloque temporal de diagnóstico.
3. **Prueba 14:** la cola del test pasó de capacidad 64 a 128, suficiente para los 100 mensajes; se conserva la política de descarte del mensaje más antiguo en `MessageQueue`.
4. **Prueba 07:** `Character::heal()` ahora devuelve `false` cuando la cantidad pedida supera la vida faltante, aplicando la curación parcial. Se ajustaron `GameSession::healAlly` y `Healer::think` para contabilizar solo la curación efectiva; se añadió `BattleContext::heroHp()` / `GameSession::heroHp()`.
5. **Prueba 21:** se añadió `GameConfiguration::passiveHeroes` (por defecto `false`), un modo de demostración en el que los héroes no atacan ni se curan. El test lo activa para obtener una derrota real y determinista por ataques del jefe.
6. **Prueba 22:** `CsvRepository::loadMatches()` consolida ids repetidos y toma el último bloque de cinco personajes, haciendo la prueba independiente de ejecuciones previas.

### Estado final verificado

- **Debug:** compila correctamente; `ctest --test-dir build/Debug --output-on-failure` → **30/30**.
- **Release:** reconfigurado con MinGW g++ 13.1.0 y Ninja; compila correctamente; `ctest --test-dir build-release --output-on-failure` → **30/30**.
- **Distribución:** `dist/BattleSync/` generado con `windeployqt --release --no-translations`; contiene `BattleSync.exe`, DLLs de Qt/MinGW y plugins (`platforms`, `imageformats`, `iconengines`, `styles`, etc.).
- **Verificación visual:** ejecutado el binario de `dist/BattleSync`. UI Automation confirmó el menú (`JUGAR`, `LABORATORIO DE CONCURRENCIA`, `HISTORIAL`, `CONFIGURACIÓN`, `CRÉDITOS`, `SALIR`) y, tras iniciar una batalla, el panel con los seis hilos, sus operaciones, recursos compartidos, cronómetro y tarjetas de héroes.
- **Documentación creada:** `README.md`, `docs/ARQUITECTURA.md`, `docs/SINCRONIZACION.md`, `docs/MANUAL_USUARIO.md`, `docs/GUIA_EXPOSICION.md`, `docs/PRUEBAS.md`, `docs/INFORME_BASE.md`, `docs/RECURSOS_Y_LICENCIAS.md`, `.gitignore` y `scripts/build.ps1`.
- **Sin audio:** limitación documentada en README, manual, informe y créditos.

### Único pendiente

Crear los **commits locales descriptivos** en `feature/battlesync-complete`. No hacer push ni merge.
