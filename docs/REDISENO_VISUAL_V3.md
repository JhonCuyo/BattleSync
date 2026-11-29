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
Resultados, historial, ajustes y créditos reorganizados con jerarquía visual, scroll y textos adaptados. Los resultados cancelados no se presentan como derrotas. No existen controles de volumen decorativos porque el proyecto no incluye audio.

### Etapa 7 — Verificación
Pendiente de completar con los resultados finales de compilación, CTest, capturas y despliegue.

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
- La revisión humana interactiva de cada transición y combinación de resolución/escalado de Windows puede quedar fuera del entorno automatizado; se documenta explícitamente lo verificado y lo no verificado.

## 8. Estado final

Pendiente de actualizar tras la etapa 7.
