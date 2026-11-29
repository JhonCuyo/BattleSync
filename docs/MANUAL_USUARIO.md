# Manual de usuario

## Inicio

Ejecuta `BattleSync.exe` desde `build/Debug/bin`, `build-release/bin` o `dist/BattleSync`. Se abre el menú principal con accesos a:

- **Nueva batalla**
- **Laboratorio de concurrencia**
- **Historial de partidas**
- **Ajustes**
- **Créditos**

---

## Configuración de la batalla

La pantalla de configuración permite elegir:

| Opción | Valores |
|---|---|
| Modo | Automático o Manual |
| Héroe controlado | Guerrero, Mago, Arquero, Asesino, Sanador (solo en Manual) |
| Sincronización | Activada / Desactivada (demo comparativa) |
| Dificultad | Novato, Normal, Pesadilla |
| Velocidad | ×0.25 a ×4 |
| Vida del jefe | 500–5000 HP |
| Pociones iniciales | 1–10 |
| Capacidad de la estación | 1–4 |
| Semilla | entero > 0 (reproducibilidad) |

Pulsa **Comenzar** para abrir la pantalla de combate.

---

## Pantalla de combate

### Zona central

- Escena 2D con el jefe arriba, cinco héroes, estación de curación a la izquierda, pociones y cofre a la derecha.
- Texto flotante con el daño, críticos y curación.
- El jefe cambia de tamaño y color de fase: Guardian → Fury → Abyss.

### Cabecera

- Barra de vida del jefe y fase actual.
- Cronómetro de simulación.
- Botones: pausa/reanudar, detener, velocidad, panel técnico y salir.

### Panel técnico (botón «◧ Panel técnico»)

Muestra en vivo:

- **Monitor de hilos:** los seis hilos, su estado, operación, recurso, espera y número de operaciones.
- **Recursos compartidos:** pociones, estación, cofre, bloqueos, mensajes, secciones críticas, conflictos y totales.
- **Registro de eventos:** cada evento con tiempo, tipo y mecanismo utilizado.

### Tarjetas de héroes

Abajo se muestra para cada héroe: icono, nombre (marcado «(TÚ)» si es manual), vida, estado y daño/cooldown/pociones.

### Controles de teclado

| Tecla | Acción |
|---|---|
| `W` `A` `S` `D` | Mover al héroe controlado |
| `Espacio` | Ataque básico |
| `Q` | Habilidad especial |
| `E` | Entrar en la estación de curación |
| `R` | Beber una poción |
| `F` | Defender durante un instante |
| `Esc` | Pausar / reanudar |

Los comandos se envían al hilo del héroe; la interfaz responde con la siguiente instantánea.

### Finalización

Al caer el jefe aparece la pantalla de resultados con estadísticas y se abre el cofre: cinco hilos compiten por los objetos. Si caen los cinco héroes, se muestra «DERROTA». En cualquier caso se guarda la partida en CSV.

---

## Laboratorio de concurrencia

1. Elige uno de los seis experimentos.
2. Marca o desmarca «Mecanismo de sincronización activado».
3. Ajusta hilos (2–8), capacidad/pociones (1–4), operaciones (100–20000) y repeticiones (1–6).
4. Pulsa **EJECUTAR EXPERIMENTO**.
5. Compara «Resultado esperado» con «Resultado obtenido», lee el veredicto y la tabla de hilos.
6. Pulsa **Reiniciar** para limpiar la vista o **Volver al menú**.

Cada ejecución se registra en `experimentos.csv`.

---

## Historial

- Filtra por fecha (`YYYY-MM-DD`), modo, resultado y «Solo sincronizadas».
- **Actualizar** recarga los CSV.
- **Ver resultado** abre el detalle de la partida seleccionada con estadísticas por personaje.
- **Comparar** muestra dos partidas seleccionadas con Ctrl+clic.
- **Exportar CSV** copia `partidas.csv` a la ruta elegida.

---

## Ajustes

Permite elegir resolución (1280×720, 1366×768 o 1920×1080), pantalla completa, velocidad predeterminada y efectos visuales. También muestra controles de volumen general, efectos y música que se conservan en `QSettings` para una futura capa de sonido; **BattleSync no incluye archivos de audio**. Pulsa **Aplicar y guardar** o **Restaurar valores**.

---

## Créditos

Lista de recursos originales, herramientas y limitaciones (sin audio).
