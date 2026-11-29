# Guía de exposición (10 minutos)

Guion sugerido para demostrar BattleSync en clase o en una defensa.

---

## Minuto 0–1 · Presentación

> «BattleSync es un juego 2D donde cinco héroes y un jefe son hilos reales. La interfaz no simula la concurrencia: solo observa instantáneas. El objetivo es ver los mecanismos de sincronización de SO funcionando mientras se juega.»

Mostrar el menú y la pantalla de configuración.

---

## Minuto 1–2 · Arquitectura

Abrir `docs/ARQUITECTURA.md` y señalar:

- seis `std::jthread`, barrera de inicio;
- `SimulationController` con `QTimer` de 40 ms;
- ningún hilo de juego toca widgets.

Frase clave: **«El motor publica; la UI consume.»**

---

## Minuto 2–4 · Batalla en vivo

1. Configurar: Automático, sincronización **Activada**, Pesadilla, ×2, jefe 2000 HP.
2. Iniciar y mostrar:
   - barras de vida y fases del jefe;
   - texto flotante de daño;
   - tarjetas de héroes actualizadas.
3. Abrir el **panel técnico** y destacar los seis hilos con su operación actual.

Pregunta al público: *¿Qué pasa si dos héroes beben la última poción a la vez?*

---

## Minuto 4–5 · Pausa y recursos

- Pulsar `Esc`: el cronómetro se detiene pero los hilos siguen vivos esperando en la `condition_variable`.
- Reanudar y señalar la estación de curación: dos permisos, los demás hilos esperan.
- Cambiar velocidad a ×4 para acelerar las fases.

---

## Minuto 5–7 · Laboratorio

Ejecutar en orden:

1. **Experimento 1 (mútex):** 100 − 30 − 40 = 30 HP.
2. Repetir con sincronización desactivada: se pierde una actualización.
3. **Experimento 2 (semáforos):** ocupación nunca supera la capacidad.
4. **Experimento 6 (atómicos):** `fetch_add` frente a `load/store`.

Mostrar que cada resultado se guarda en `experimentos.csv`.

---

## Minuto 7–8 · Paso de mensajes y spinlocks

- Experimento 5: productores → cola → consumidor → `close()` ordenado.
- Experimento 4: comparar spinlock y mútex; explicar que el spinlock gira activamente y conviene en secciones muy breves.

---

## Minuto 8–9 · Persistencia e historial

Abrir **Historial**:

- filtrar por resultado;
- ver detalle de una partida;
- comparar una partida sincronizada con una no sincronizada;
- exportar CSV.

Mencionar los cinco archivos bajo `AppDataLocation`.

---

## Minuto 9–10 · Cierre

- Mostrar `ctest`: 30/30 pruebas.
- Mencionar la versión Release empaquetada con `windeployqt` en `dist/BattleSync`.
- Conclusión:

> «Cada mecanismo tiene un coste: el mútex protege pero bloquea, el semáforo limita capacidad, el monitor espera con predicado, el spinlock gira, la cola desacopla productores y consumidores, y los atómicos son indivisibles solo por operación. BattleSync los hace visibles durante una batalla real.»

---

## Preguntas frecuentes

**¿Hay audio?** No. Es una limitación declarada; no se incluyeron archivos de sonido.

**¿Las pruebas sin sincronización causan carreras de datos reales?** No. Usan atómicos y pausas controladas para simular intercalados de forma segura.

**¿Se puede reproducir una partida?** Sí: la semilla y la configuración se guardan en CSV; con la misma semilla, la secuencia de RNG es reproducible.

**¿Los hilos tocan la interfaz?** No. Toda comunicación UI ↔ motor pasa por instantáneas y eventos drenados en el hilo GUI.
