# Informe base del proyecto

## 1. Objetivo

BattleSync: Concurrent Boss Battle es un videojuego 2D desarrollado en C++20 y Qt 6 Widgets cuyo propósito es demostrar de forma interactiva los mecanismos de sincronización de sistemas operativos. El jugador configura una batalla, observa el combate en tiempo real y puede abrir un panel técnico que muestra el estado de los hilos y los recursos compartidos.

## 2. Alcance completado

- Motor concurrente con cinco héroes y un jefe, cada uno en un `std::jthread` real.
- Combate con fases, habilidades, daño, curación, defensa, esquivas y recompensas.
- Modos automático, manual y laboratorio.
- Seis mecanismos de sincronización aplicados tanto al juego como a experimentos independientes.
- Monitor técnico en vivo y persistencia de partidas/eventos/experimentos en CSV.
- Interfaz completa con nueve pantallas y tema oscuro.
- 30 pruebas automáticas y empaquetado Release con `windeployqt`.
- Recursos gráficos SVG originales generados por script.

## 3. Decisiones de diseño

### Separación motor / interfaz

La UI solo consume `GameSnapshot` y `GameEvent`. `SimulationController` drena eventos y publica instantáneas cada 40 ms en el hilo GUI. Esto evita carreras entre hilos de juego y widgets, y hace que el panel técnico sea una observación, no una interferencia.

### Barrera de inicio y apagado ordenado

Los seis hilos esperan en `std::barrier<6>`. La pausa usa `condition_variable`; la cancelación usa `stop_source`. `stop()` despierta esperas, cierra la estación, hace `join()` y cierra el despachador. Las pruebas 24 y 25 cubren estos caminos.

### Comparación segura

La modalidad «sin sincronización» no introduce carreras de datos sobre variables ordinarias: usa atómicos y pausas controladas para recrear el intercalado. Así se puede enseñar la pérdida de actualizaciones sin riesgo de comportamiento indefinido.

### Persistencia

Los CSV se escriben con `QMutex` y escape de campos. Al cargar, los ids repetidos se consolidan y se conserva el último bloque de cinco personajes, de modo que el historial es estable aunque se repita el mismo id de prueba.

## 4. Herramientas

- Lenguaje: C++20.
- GUI: Qt 6.12.0 (Core, Gui, Widgets, Test).
- Build: CMake 3.29.2 (MinGW Makefiles para Debug, Ninja para Release).
- Compilador: MinGW g++ 13.1.0.
- Pruebas: CTest.
- Empaquetado: `windeployqt`.
- Control de versiones: Git, rama local `feature/battlesync-complete`.

## 5. Verificación

- Debug: compila sin errores; `ctest` → 30/30.
- Release: compila sin errores; `ctest` → 30/30.
- Distribución: `dist/BattleSync/BattleSync.exe` con DDLs y plugins de Qt desplegados.
- Sin audio: limitación documentada.

## 6. Limitaciones y trabajo futuro

- No se incluye audio.
- La IA es deliberadamente simple para que la sincronización sea visible.
- El laboratorio mide tiempos con `steady_clock`; las cifras dependen del equipo.
- No se han probado otras plataformas distintas de Windows con Qt MinGW.

## 7. Conclusión

El proyecto cumple los objetivos planteados: los seis mecanismos no son solo código aislado, sino que participan en una batalla jugable y en experimentos reproducibles. La interfaz permite pasar de la observación casual al análisis técnico sin cambiar de aplicación.
