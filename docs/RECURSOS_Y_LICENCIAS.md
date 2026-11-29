# Recursos y licencias

## Recursos gráficos

Todos los recursos visuales del proyecto son **originales** y fueron generados por `scripts/generate_assets.py`, que escribe SVG directamente. No se descargaron imágenes, sprites ni fuentes de terceros.

| Ruta | Contenido |
|---|---|
| `assets/backgrounds/menu.svg` | Fondo del menú. |
| `assets/backgrounds/arena.svg` | Campo de batalla 960×540. |
| `assets/bosses/guardian.svg` | The Abyss Guardian. |
| `assets/characters/*.svg` | Cinco héroes. |
| `assets/icons/*.svg` | Logo, reloj, escudo, poción, cofre, estación y habilidades. |
| `assets/effects/*.svg` | Ataques, magia, flechas, proyectiles, curación, anillo y brasas. |
| `resources/styles/dark.qss` | Tema oscuro de la interfaz (única copia, integrada en el QRC). |

Para regenerarlos:

```powershell
python scripts/generate_assets.py
```

Los SVG se integran en el ejecutable mediante `resources/resources.qrc`. AUTORCC resuelve los alias desde `resources/`, por lo que se usan rutas `../assets/...`. La hoja de estilo se consolidó en `resources/styles/dark.qss`; el duplicado anterior `styles/dark.qss` se eliminó del repositorio para evitar dos fuentes de verdad.

## Dependencias de software

| Componente | Uso | Licencia |
|---|---|---|
| Qt 6 (Core, Gui, Widgets, Test) | Interfaz, eventos, temporizadores, CSV, QRC | LGPL 3.0 / GPL 3.0 según distribución; se recomienda LGPL para uso dinámico. |
| MinGW-w64 / GCC 13.1.0 | Compilador y runtime | GPL con excepción de runtime (GCC Runtime Library Exception). |
| CMake | Sistema de build | BSD 3-Clause. |
| Ninja / MinGW Makefiles | Generadores de build | Apache 2.0 / GPL respectivamente. |
| Python 3 | Generador de SVG | PSF License. |

Los binarios de Qt desplegados en `dist/BattleSync/` se distribuyen con `windeployqt`. Consulta la documentación oficial de Qt para cumplir con las obligaciones de licencia al redistribuir.

## Audio

El proyecto **no incluye audio**. No se crearon ni referenciaron archivos de sonido; esta limitación se documenta explícitamente en `README.md` y en la pantalla de créditos.

## Datos generados

Los archivos CSV se crean en tiempo de ejecución bajo `QStandardPaths::AppDataLocation` (normalmente `%APPDATA%/BattleSync` en Windows). No se versionan.

## Propiedad intelectual

Código y recursos SVG creados para este proyecto. No se reutilizan assets externos. Las marcas mencionadas (Qt, MinGW, CMake) pertenecen a sus respectivos propietarios y se citan solo con fines de atribución técnica.
