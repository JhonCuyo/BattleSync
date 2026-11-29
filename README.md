# BattleSync: Concurrent Boss Battle (V2.0)

Videojuego 2D en C++20 y Qt 6 Widgets que muestra, en tiempo real, cómo seis hilos reales cooperan —y compiten— durante una batalla contra **The Abyss Guardian**. Cada héroe y el jefe tienen su propio `std::jthread`; la interfaz nunca toca el estado del motor: consume instantáneas publicadas por `SimulationController` mediante un `QTimer` de 40 ms.

El proyecto es una demostración docente de los mecanismos de sincronización de sistemas operativos: mútex, semáforos, monitores, spinlocks, paso de mensajes y operaciones atómicas. Incluye un laboratorio con seis experimentos ejecutables, persistencia CSV y un monitor técnico en vivo.

---

## Características

- **Combate real:** cinco clases (Guerrero, Mago, Arquero, Asesino, Sanador), habilidades, cooldowns, críticos, esquivas, defensa, curación, tres fases del jefe y recompensas concurrentes.
- **Hilos reales:** cinco héroes + jefe (`std::jthread`), barrera de inicio, pausa con `condition_variable`, cancelación con `stop_source` y apagado ordenado.
- **Seis mecanismos de sincronización**, con modo comparativo sincronizado / no sincronizado (sin carreras de datos reales sobre memoria ordinaria).
- **Laboratorio asíncrono:** seis experimentos con parámetros configurables, resultado esperado/obtenido, progreso real, estados de hilo y cancelación segura en un `QThread`.
- **Monitor técnico:** estado de cada hilo, operación actual, recurso compartido, espera acumulada y métricas del motor.
- **Persistencia CSV:** partidas, personajes, estadísticas, eventos y experimentos en `QStandardPaths::AppDataLocation`.
- **Interfaz completa:** menú, configuración, batalla, laboratorio, historial con filtros/comparación/exportación, ajustes, resultados y créditos.
- **Recursos originales:** 26 SVG generados por `scripts/generate_assets.py`, integrados con QRC y tema oscuro QSS.

> No se incluye audio. Es una limitación deliberada: no se inventan archivos de sonido.

---

## Requisitos

- CMake ≥ 3.22
- Compilador C++20 (verificado con MinGW 13.1.0)
- Qt 6.2+ (verificado con Qt 6.12.0, componentes Core, Gui, Widgets y Test)
- Git (opcional, para el historial local)

---

## Compilación

```powershell
$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH

# Debug
cmake -S . -B build/Debug -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Debug `
  '-DCMAKE_PREFIX_PATH=C:\Qt\6.12.0\mingw_64' `
  '-DCMAKE_CXX_COMPILER=C:\Qt\Tools\mingw1310_64\bin\g++.exe'
cmake --build build/Debug -j 4

# Release
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release `
  '-DCMAKE_PREFIX_PATH=C:\Qt\6.12.0\mingw_64' `
  '-DCMAKE_CXX_COMPILER=C:\Qt\Tools\mingw1310_64\bin\g++.exe'
cmake --build build-release -j 4
```

También está disponible `scripts/build.ps1` para automatizar configuración, compilación, pruebas y empaquetado.

### Ejecutar

```powershell
.\build\Debug\bin\BattleSync.exe
.\build-release\bin\BattleSync.exe
```

### Pruebas

```powershell
ctest --test-dir build/Debug --output-on-failure
ctest --test-dir build-release --output-on-failure
```

Las 50 pruebas (30 de V1 + 20 de V2) están en `tests/test_battlesync.cpp` y se registran como `BattleSyncTests` en CTest. Resultado verificado: **50/50 en Debug y Release**.

### Distribución

```powershell
$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
New-Item -ItemType Directory -Force -Path 'dist\BattleSync' | Out-Null
Copy-Item -Force 'build-release\bin\BattleSync.exe' 'dist\BattleSync\BattleSync.exe'
windeployqt --release --no-translations 'dist\BattleSync\BattleSync.exe'
```

El resultado queda en `dist/BattleSync/`.

---

## Controles

| Tecla | Acción |
|---|---|
| `W` `A` `S` `D` | Mover al héroe controlado (modo manual) |
| `Espacio` | Ataque básico |
| `Q` | Habilidad especial |
| `E` | Usar estación de curación |
| `R` | Beber poción |
| `F` | Defender |
| `Esc` | Pausar / reanudar |

También hay botones para pausa, velocidad (×0.25 a ×4), panel técnico, detención y salida.

---

## Documentación

- `docs/ARQUITECTURA.md` — módulos, hilos y flujo de datos.
- `docs/SINCRONIZACION.md` — los seis mecanismos y dónde se aplican.
- `docs/MANUAL_USUARIO.md` — uso de todas las pantallas.
- `docs/GUIA_EXPOSICION.md` — guion de demostración en 10 minutos.
- `docs/PRUEBAS.md` — las 50 pruebas y cómo ejecutarlas.
- `docs/MEJORAS_V2.md` — errores corregidos, mejoras y verificación de V2.0.
- `docs/INFORME_BASE.md` — memoria técnica del proyecto.
- `docs/RECURSOS_Y_LICENCIAS.md` — origen de recursos y licencias.
- `PROGRESO.md` — registro de avance y puntos de continuación.

---

## Estado

Rama local: `feature/battlesync-v2-improvements` (V2.0). No se publica ni se hace push; todos los commits son locales. El ejecutable empaquetado está en `dist/BattleSync/BattleSync.exe`.
