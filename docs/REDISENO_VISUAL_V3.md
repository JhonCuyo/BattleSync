# BattleSync V3.0 — Rediseño visual integral y UX

## 1. Alcance

BattleSync V3.0 es un rediseño completo de la capa visual y de la experiencia de uso. El motor concurrente, la persistencia, las reglas, las estadísticas y las 50 pruebas existentes se conservan. No se reescribió el núcleo: todos los cambios de `src/core`, `src/characters`, `src/laboratory`, `src/network` y `src/persistence` se limitan a lo estrictamente necesario para exponer datos reales a la interfaz.

Rama de trabajo: `feature/battlesync-v3-visual-ux`. No se ha realizado push ni merge.

## 2. Dirección de arte

- Identidad: fantasía medieval oscura con influencia de pixel art.
- Paleta canónica centralizada en `src/ui/theme/Theme.h`:
  - Abismo `#08080A` (predominante)
  - Ceniza `#18171C`
  - Sangre `#8C2332`
  - Oro `#C6A15B`
  - Arcano `#7954A3`
  - Vital `#4F9870`
  - Texto `#E8DFC9`
- Tipografía de pantalla y texto centralizada en `Theme` (Palatino/Georgia para títulos, Segoe UI para cuerpo, Consolas para datos técnicos).
- El QSS (`resources/styles/dark.qss`) usa selectores por `objectName`, tipo de control, propiedades dinámicas y seudoclases `hover`, `pressed`, `focus`, `checked`, `disabled`. No existe una regla global `QWidget` que fuerce fondos.

## 3. Sistema de componentes

`src/ui/components/` concentra los elementos reutilizables:

- `GameButton`: botón con roles Primary, Secondary, Navigation, Destructive y Ghost.
- `SectionHeader`: título y subtítulo de sección.
- `HealthBar`: barra pintada para jefe, héroe o recurso, con texto real.
- `StatusIndicator`: estado con símbolo y texto, nunca solo color.
- `StatCard`: métrica con etiqueta y valor.
- `HeroCard`: tarjeta seleccionable con retrato, clase, estadísticas y habilidad.
- `ArenaView`: vista de arena con escalado proporcional estable.
- `MechanismStage`: escenario visual del laboratorio alimentado por `ExperimentResult` real.

## 4. Recursos originales

`scripts/generate_assets.py` regenera de forma determinista todos los recursos V3 (sin descargas ni licencias de terceros):

- Cinco héroes con siluetas, armas y retratos diferenciados.
- Tres fases del Guardián del Abismo con aura y paleta propia.
- Fondos de menú y arena de 1280×720 y 960×540 con arcos góticos, antorchas y profundidad.
- Diecisiete iconos y trece efectos, con el anillo y el filtro del jefe corregidos.
- Cinco spritesheets PNG de 14 frames (1344×112) en orden: idle0, idle1, move0, move1, attack0..2, damage, defend, heal0..1, waiting, usingResource, defeated.

## 5. Cambios por etapa

### Etapa 1 — Sistema visual
Tema centralizado, QSS reestructurado, componentes base y nombres de objeto estables para las ocho páginas.

### Etapa 2 — Recursos gráficos
Generador V3, assets originales y QRC consolidado con 50 aliases.

### Etapa 3 — Combate
Barra del jefe, arena adaptable, HUD compacto, barra de acciones separada, panel técnico con cinco pestañas y filtros, overlay de pausa y guía de controles. `CharacterSprite` usa spritesheets con reloj de render independiente; `GameScene` usa caché de pixmaps, efectos por clase y aura por fase.

### Etapa 4 — Navegación
Menú inmersivo con fondos proporcionales, brasas deterministas y navegación temática. Selección de héroe con tarjetas reales y vista previa; modo automático y manual claramente diferenciados.

### Etapa 5 — Laboratorio
Navegación lateral por los seis mecanismos, escenario visual con estados reales de hilos, configuración, progreso, tarjetas de resultado y registro real. Arquitectura asíncrona `ExperimentWorker` conservada.

### Etapa 6 — Pantallas secundarias
Resultados, historial, ajustes y créditos reorganizados con jerarquía visual, scroll y textos adaptados. `ResultsWidget` usa `Outcome` real, ocho `StatCard` de `snapshot.stats`, recursos reales, tarjetas de equipo y tabla de hilos. Los resultados cancelados se rotulan «PARTIDA CANCELADA» con estado neutral, nunca como derrota. `HistoryWidget` conserva filtros y añade orden, estados vacíos/cargando y diálogos de detalle/comparación con datos del CSV. `SettingsWidget` elimina los tres sliders de volumen inactivos y documenta solo las opciones reales persistas; `CreditsWidget` reparte el contenido en secciones con `wordWrap` y `QScrollArea`.

### Etapa 7 — Verificación
Ver detalle en la sección 8. Incluye compilación Debug y Release, 50/50 pruebas en ambos modos, capturas de las ocho páginas y recorridos reales en cinco resoluciones, captura fullscreen y regeneración de `dist/BattleSync/` con `windeployqt`.

## 6. Evidencia visual

Las capturas se generan con el objetivo `BattleSyncScreenshots`, que aplica el mismo tema que la aplicación y usa `QWidget::grab()` para producción reproducible.

- Antes: `docs/screenshots/before/`
- Después: `docs/screenshots/after/`

La carpeta `before` contiene la referencia V2. La carpeta `after` se regenera desde el ejecutable V3 a 1280×720 y resoluciones adicionales.

## 7. Decisiones y limitaciones

- El audio no se ha añadido: no hay control de volumen funcional ni decorativo.
- Las coordenadas lógicas de la arena siguen siendo `960×540`; el escalado es solo visual.
- El panel técnico es redimensionable y su visibilidad se persiste en `QSettings`.
- El reloj de renderizado del sprite es independiente del reloj de simulación, pero la posición y el estado provienen del `GameSnapshot`.
- La verificación automática cubre composición, ausencia de desbordes evidentes y capturas reproducibles. La revisión humana interactiva de transiciones y de escalado de Windows a 125 %/150 % no está disponible en este entorno; se documenta como no verificada.
- El escritorio virtual usado para las pruebas tiene 1920×1080 pixels. Las cinco resoluciones se capturan con el plugin `offscreen` de Qt para obtener dimensiones exactas sin depender del marco de ventana ni del tamaño físico del monitor; la captura `fullscreen` se realiza en pantalla.
- `windeployqt` emite un aviso no fatal sobre `dxcompiler.dll`/`dxil.dll`; el despliegue termina correctamente y contiene los binarios y plugins Qt necesarios.

## 8. Verificación final

| Comprobación | Resultado |
| --- | --- |
| Build Debug (`cmake --build build/Debug -j 4`) | OK |
| CTest Debug | OK · 50/50 pruebas, 0 fallos |
| Build Release (`cmake --build build-release -j 4`) | OK |
| CTest Release | OK · 50/50 pruebas, 0 fallos |
| Capturas 1280×720 | OK · imágenes exactas y recorrido completo |
| Capturas 1366×768 | OK · imágenes exactas y recorrido completo |
| Capturas 1600×900 | OK · imágenes exactas y recorrido completo |
| Capturas 1920×1080 | OK · 1920×1080 exacto |
| Capturas 2560×1440 | OK · 2560×1440 exacto |
| Captura fullscreen | OK · 1920×1080 en pantalla |
| `dist/BattleSync/` con `windeployqt` | OK · exe, DLLs Qt/MinGW y plugins `platforms`, `imageformats`, `styles`, etc. |

Cada carpeta de resolución contiene 23 capturas: las ocho páginas por `objectName`, la ventana completa correspondiente y los recorridos reales `10_setup_opened`, `11_battle_running`, `12_battle_paused`, `13_laboratory_opened`, `14_laboratory_result` y `15_results_real`. `15_results_real.png` se obtiene tras una batalla real acelerada a ×4 mediante el control de velocidad existente, sin datos sintéticos.

Logs y evidencia: `docs/verification/` y `docs/screenshots/after/`. El guion reproducible es `scripts/verify_v3.ps1`.

## 9. Resumen de commits locales

- `d7a88f3` — Etapa 1: sistema visual, tema QSS y componentes reutilizables.
- `b8491d9` — Etapa 2: recursos visuales originales y spritesheets animadas.
- `8a5f10f` — Etapas 2–3: arena adaptable, HUD, animaciones por spritesheet y panel técnico.
- `31468ae` — Etapa 4: menú inmersivo y selección visual de héroes.
- `d983c92` — Etapas 5–6: rediseño de resultados, historial, ajustes y créditos.
- `128cc0e` — Etapa 5: laboratorio visual, capturas estables y guion de verificación.
- `f7527ba` — Etapa 7: corrección de overlays, verificación, capturas finales, despliegue y reporte.

No se ha realizado push ni merge.
