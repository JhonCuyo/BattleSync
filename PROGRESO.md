# PROGRESO DE BATTLESYNC

**Estado actual:** V3.0 terminada y verificada en Debug y Release.  
**Rama activa:** `feature/battlesync-v3-visual-ux` (local; **sin push ni merge**).  
**Rama base:** `feature/battlesync-v2-improvements` (V2 terminada y verificada 50/50).  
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

El objetivo de V2 fue corregir, completar y explicar mejor lo que ya existía, sin rehacer el proyecto.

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
- UTF-8 dañado en textos (`·`, `sincronización`, `héroes`, `Mútex`, etc.).
- Dos hojas de estilo duplicadas (`styles/dark.qss` y `resources/styles/dark.qss`).

---

## 2. Etapa 1 — Núcleo crítico (COMPLETADA Y COMMITEADA)

Commit local: `fix(v2): consolidar daño efectivo, ciclo de vida y recursos compartidos` (`63f3c2f`).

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

Verificación: compilación correcta y **30/30 pruebas V1** en 24,23 s.

---

## 3. Etapa 2 — Concurrencia y laboratorio (COMPLETADA)

- `ExperimentRunner` acepta `std::stop_token` y una callback de progreso real; los seis experimentos informan `ExperimentStatus` y estados de hilo.
- `ExperimentWorker` (`QThread`) ejecuta el laboratorio fuera del hilo GUI; `requestCancel()` solo señala el `stop_source`.
- `LaboratoryWidget` muestra progreso, estados y cancelación sin bloquear la interfaz.
- `SpinLock::try_lock()` contabiliza los intentos fallidos; la contención mostrada es medida, no estimada.
- `monitorExperiment()` notifica mientras queden recursos y hilos esperando.
- **Error encontrado durante las pruebas:** el mútex, el `condition_variable` y los contadores del monitor se destruían al salir de la rama `if` antes de que terminaran los hilos que los capturaban por referencia. Se corrigió uniendo los hilos dentro de cada rama; ya no hay uso después de destrucción.
- Se consolidó la hoja de estilo en `resources/styles/dark.qss` y se eliminó el duplicado `styles/dark.qss`.

---

## 4. Etapa 3 — Interfaz y configuración (COMPLETADA)

- `BattleWidget` incorpora pestañas técnicas con tablas que se actualizan sin reconstruir widgets.
- `GameScene` muestra avisos `Telegraph`, pistas `Hint`, reposiciones `Replenish` y daño/curación efectivos; los efectos son configurables.
- `fitInView()` ajusta la arena a cualquier tamaño de ventana.
- Foco de teclado explícito para el combate manual; botones y teclas respetan alcance, cooldown y pausa.
- `QSettings` se aplican realmente: resolución, pantalla completa, velocidad y efectos.
- Versión mostrada: **2.0**. Guardado único de resultados; las partidas canceladas no se persisten ni se muestran como derrota.

---

## 5. Etapa 4 — Pruebas, empaquetado y documentación (COMPLETADA)

- `tests/test_battlesync.cpp` pasó de 30 a **50 pruebas**: reloj acumulativo, daño detallado, cancelación, finalización idempotente, eventos finales, devolución de pociones, curación efectiva, estación RAII, cola cancelable y con desbordamiento, eventos críticos, seis experimentos V2 y CSV aislado.
- **Errores detectados y corregidos durante esta etapa:**
  1. Los eventos `Reward` se perdían porque la cola se cerraba antes de `grantRewards()`. `finalizeBattle()` une los hilos, reparte recompensas y solo después cierra la cola.
  2. La aserción posterior a `HealingStation::shutdown()` era incorrecta; `release()` es idempotente tras el cierre.
  3. `monitorExperiment()` podía quedarse esperando aunque quedasen recursos; se ajustó la notificación.
  4. La prueba 13 era sensible al timing; se estabilizó con barrera y sección de 10 us.
  5. La prueba 40 usaba un `stop_source` distinto del `jthread`; se corrigió para usar `consumer.get_stop_source()`.
  6. La demo sin mútex podía no reproducir la pérdida; se añadió una barrera de lectura para que ambas lecturas ocurran antes de cualquier escritura.
  7. Los nombres de estado esperados en pruebas y documentación eran `Superado`; el valor real coherente es `Correcto`.
- Se retiró toda instrumentación de depuración (`MARK`/`MON`/contadores temporales).
- Compilación y CTest en Debug y Release: **50/50**.
- `dist/BattleSync/` regenerado con `windeployqt --release --no-translations`; ejecutable iniciado y ventana verificada.
- Documentación actualizada: `README.md`, `PROGRESO.md`, `docs/PRUEBAS.md`, `docs/ARQUITECTURA.md`, `docs/RECURSOS_Y_LICENCIAS.md` y nuevo `docs/MEJORAS_V2.md`.

---

## 6. Verificación final

```powershell
$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
cmake --build build/Debug -j 4
ctest --test-dir build/Debug --output-on-failure
cmake --build build-release -j 4
ctest --test-dir build-release --output-on-failure
```

| Configuración | Resultado | Tiempo CTest |
|---|---|---|
| Debug (MinGW Makefiles) | **50/50**, 0 fallos | 31,26 s |
| Release (Ninja) | **50/50**, 0 fallos | 33,71 s |

Ejecutable distribuible: `dist/BattleSync/BattleSync.exe` (iniciado correctamente; título de ventana «BattleSync · Concurrent Boss Battle»).

### Verificación visual pendiente
No se dispone de una sesión gráfica interactiva para revisar manualmente cada pestaña, efecto y transición. La ventana y el título se confirmaron por automatización, pero queda pendiente una revisión humana de: pestañas técnicas, `fitInView()` al redimensionar, efectos `Telegraph/Hint/Replenish`, foco de teclado y persistencia de `QSettings` entre reinicios.

---

## 7. Estado de artefactos

### Debug
- Generador: MinGW Makefiles.
- Ejecutable: `build/Debug/bin/BattleSync.exe`.
- Tests: `build/Debug/battlesync_tests.exe`.
- Biblioteca: `build/Debug/libbattlesync_core.a`.

### Release
- Generador: Ninja.
- Ejecutable: `build-release/bin/BattleSync.exe`.
- Tests: `build-release/battlesync_tests.exe`.

### Distribución
- `dist/BattleSync/` contiene la versión V2.0 con sus dependencias Qt desplegadas.

---

## 8. Convenciones de trabajo

- Usar Qt `C:\Qt\6.12.0\mingw_64`.
- Usar MinGW `C:\Qt\Tools\mingw1310_64\bin\g++.exe`.
- No usar el compilador de Strawberry Perl.
- No inventar datos, resultados ni funcionalidad.
- No eliminar el historial ni datos personales del usuario.
- No hacer push ni merge sin autorización.

---

# V3.0 — Rediseño visual integral y UX (en curso)

## Etapa 1 — Sistema visual (completada)

- Rama local `feature/battlesync-v3-visual-ux` creada desde V2.0; sin push ni merge.
- Auditoría de la capa gráfica: `MainWindow`, 8 pantallas, QSS, QRC y assets SVG.
- Referencia inicial capturada con la nueva herramienta `tools/screenshots.cpp` en `docs/screenshots/before/`.
- Paleta única V3 centralizada en `src/ui/theme/Theme.h` (abismo, ceniza, sangre, oro, arcano, vital, texto).
- `Theme::apply()` aplica tipografía y QSS desde un único punto (`src/main.cpp`); versión de aplicación actualizada a 3.0.0.
- `resources/styles/dark.qss` reestructurado: sin regla global `QWidget`, selectores por página, rol de botón, tarjetas, barras, estados, foco, deshabilitados y tooltips.
- Componentes reutilizables nuevos en `src/ui/components/GameWidgets.*`: `GameButton`, `SectionHeader`, `HealthBar`, `StatusIndicator`, `StatCard`, `HeroCard`.
- `MainWindow` asigna `objectName` estable a cada página (`pageMenu` … `pageCredits`) para QSS y automatización.
- Herramienta de capturas corregida para cargar el mismo tema que la aplicación.

## Etapa 2 — Recursos gráficos (completada)

- Generador V3 reescrito en `scripts/generate_assets.py`: personajes y retratos diferenciados, tres fases del guardián, fondos de menú/arena góticos, 17 iconos, 13 efectos y 5 spritesheets PNG de 14 frames.
- Corregidos los bugs heredados: armas fuera del viewBox en los cinco héroes, `stdDeviation` con color en el jefe y anillo de efectos recortado.
- `resources/resources.qrc` consolidado con 50 aliases; sin rutas absolutas ni recursos externos.
- Commit local de recursos: `b8491d9`.

## Etapa 3 — Combate (completada)

- `BattleWidget` reestructurado en cuatro zonas: barra del jefe, arena, HUD compacto y barra de acciones separada.
- `ui::ArenaView` (`src/ui/components/ArenaView.*`) gestiona `resizeEvent` y escalado proporcional sin bucles; `QSplitter` permite redimensionar y ocultar el panel técnico, recordando ancho y visibilidad en `QSettings`.
- Panel técnico ampliado a cinco pestañas (Hilos, Recursos, Eventos, Sincronización, Estadísticas) con filtros de eventos y barras visuales de recursos; se corrige la reposición de filas tras "Volver a jugar".
- HUD con retratos reales, barra de vida, estado con glifo+texto, icono de habilidad, cooldown y recursos; derrotados atenuados con pixmap, no con QSS `opacity`.
- Superposición real de pausa sobre la arena y guía de controles consultable durante la partida.
- Filtro de eventos de teclado corregido: solo consume WASD/Espacio/Q/E/R/F/Esc desde la arena; los controles conservan su navegación normal.
- `CharacterSprite` migrado a spritesheets con reloj de renderizado a 33 ms, selección de frame por estado y transición de ataque no reiniciada en cada snapshot; posición visual interpolada sin alterar la lógica.
- `GameScene` usa assets por fase del jefe, aura por fase, caché de pixmaps, efectos por clase de héroe, indicadores de peligro reales y límite de partículas activas.

## Etapa 4 — Navegación: menú y selección (completada)

- `MenuWidget` rediseñado como pantalla de inicio: fondo gótico con escalado proporcional y recorte controlado, viñeta, brasas deterministas, logotipo propio, subtítulo y navegación temática con iconos y estados.
- El temporizador ambiental se detiene cuando el menú no está visible; se elimina la reescritura del stylesheet del subtítulo 16 veces por segundo.
- `SetupWidget` sustituye el formulario por tarjetas visuales de los cinco héroes con estadísticas reales del motor (vida, daño, intervalo y habilidad), vista previa ampliada, selección de modo/dificultad/sincronización y panel avanzado plegable.
- El modo automático deshabilita la selección de héroe y explica que la IA controla a los cinco; el modo manual habilita la elección. La lógica de `GameConfiguration` permanece intacta.

## Etapa 5 — Laboratorio (implementada; verificación pendiente)

- `LaboratoryWidget` reorganizado en navegación lateral de seis mecanismos y contenido desplazable con explicación, configuración, escenario, resultados y registro.
- `ui::MechanismStage` (`src/ui/components/MechanismStage.*`) muestra hilos, estados, operación, resultado y espera exclusivamente desde `ExperimentResult.threadStates`; el progreso y el mensaje provienen de señales reales del worker.
- Resultados presentados en tarjetas de expectativa/obtención y estado con semántica de color y texto; se elimina el stylesheet inline del veredicto.
- Arquitectura asíncrona `ExperimentWorker`/`QThread` intacta. Cancelación y persistencia CSV sin cambios de comportamiento.
- Herramienta de capturas reescrita con nombres de archivo estables por `objectName`, recorrido real menú→batalla→pausa y ejecución real de un experimento de laboratorio.
- Documento `docs/REDISENO_VISUAL_V3.md` creado con alcance, sistema visual, etapas, evidencia y limitaciones.
- Script `scripts/verify_v3.ps1` preparado para builds Debug/Release, CTest, capturas a cinco resoluciones y fullscreen, y regeneración de `dist/BattleSync/` con `windeployqt`.
- Build Debug de la Etapa 5 completado correctamente; CTest y Release pendientes en la etapa final.

## Etapas 5–6 — Pantallas secundarias (completadas)

Commit local: `d983c92` — rediseño visual de resultados, historial, ajustes y créditos.

- `ResultsWidget`: banner con `Outcome` real, `StatusIndicator`, ocho `StatCard` alimentados por `snapshot.stats`, recursos reales, tarjetas de equipo con barras de vida y tabla de hilos. «Cancelada» se muestra como partida cancelada, nunca como derrota. Se añade un diálogo de historial con datos reales de `CsvRepository` sin cambiar la API usada por `MainWindow`.
- `HistoryWidget`: filtros existentes más «Limpiar», tabla ordenable de 11 columnas reales, estados de cargando/sin resultados y diálogos de detalle y comparación con el mismo CSV.
- `SettingsWidget`: eliminados los tres sliders de volumen inactivos; solo permanecen resolución (incluida 2560×1440), pantalla completa, velocidad inicial y efectos visuales, cada uno con tooltip y aplicado desde `QSettings`.
- `CreditsWidget`: secciones Proyecto/Integrantes/Recursos con nombres exactos del archivo, `wordWrap`, ancho máximo y `QScrollArea` centrada.
- Se mantienen todas las firmas públicas, signals y slots de `MainWindow`.

## Etapa 7 — Verificación (completada)

- Corregido fallo crítico detectado por las capturas: `buildOverlays()` estaba definido pero no se invocaba, dejando `helpOverlay_` y `pauseOverlay_` nulos; al iniciar una batalla se producía una violación de acceso. Ahora se llama desde `buildUi()`, se inicializa su geometría y `resetForNewBattle()` comprueba los punteros.
- `scripts/verify_v3.ps1` ejecuta builds Debug/Release, CTest, capturas a 1280×720, 1366×768, 1600×900, 1920×1080 y 2560×1440, fullscreen, y regeneración de `dist/BattleSync/` con `windeployqt`.
- 2560×1440 se captura con `QT_QPA_PLATFORM=offscreen` porque el escritorio virtual disponible es 1920×1080; el archivo resultante mide exactamente 2560×1440.
- Resultados: Debug y Release compilan; CTest **50/50, 0 fallos** en ambos; las seis tandas de capturas terminan sin error; `dist/BattleSync/` contiene el ejecutable Release, DLLs Qt/MinGW y plugins. `windeployqt` solo emite un aviso no fatal sobre `dxcompiler.dll`/`dxil.dll`.
- Cada resolución genera 23 imágenes: ocho páginas por `objectName`, ventana completa y recorridos reales de setup, batalla en curso, pausa, laboratorio, resultado del laboratorio y resultado real de batalla (a ×4 con el control existente, sin datos sintéticos).
- Logs en `docs/verification/`; imágenes en `docs/screenshots/after/`; informe final en `docs/REDISENO_VISUAL_V3.md`.
- Sin push ni merge.
