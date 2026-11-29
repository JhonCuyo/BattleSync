# Pruebas de BattleSync

## Ejecución

```powershell
$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
ctest --test-dir build/Debug --output-on-failure
ctest --test-dir build-release --output-on-failure
```

CTest registra un único test `BattleSyncTests` que ejecuta `tests/test_battlesync.cpp`. El programa imprime cada prueba y un resumen `NN/30 pruebas`. El timeout configurado es de 300 segundos.

**Estado verificado:** 30/30 pruebas correctas en Debug y Release.

---

## Las 30 pruebas

| # | Nombre | Qué verifica |
|---|---|---|
| 01 | Creación de personajes | Cinco héroes, clases, vida máxima y pociones iniciales. |
| 02 | Cálculo de daño | Daño base, habilidades, críticos y probabilidad de esquiva. |
| 03 | Ataques simultáneos | 8000 puntos de daño concurrentes contabilizados sin pérdida. |
| 04 | Protección de la vida del jefe | Mútex vs. intercalado atómico: la demo sin sincronización nunca “gana” vida. |
| 05 | Cambios de fase | Transiciones Guardian → Fury → Abyss → Defeated sin repetirse. |
| 06 | Funcionamiento de habilidades | Multiplicadores y cooldowns por clase. |
| 07 | Curación de aliados | Curación exacta, estadística y límite de vida máxima. |
| 08 | Consumo de pociones | Agotamiento del pool y disponibilidad a cero. |
| 09 | Capacidad de la estación | Dos permisos, liberación y cancelación durante el apagado. |
| 10 | Entrega única de recompensas | Identificadores únicos y cofre vacío al final. |
| 11 | Contadores atómicos | 8000 adquisiciones exactas desde ocho hilos. |
| 12 | Funcionamiento de monitores | Registro, operación, espera medida y fin de hilo. |
| 13 | Funcionamiento de spinlocks | Incrementos protegidos exactos y contención registrada. |
| 14 | Paso de mensajes | 100 mensajes FIFO drenados y cierre ordenado. |
| 15 | Experimentos de concurrencia | Los seis experimentos pasan y generan registro de eventos. |
| 16 | Inicio de partida | Seis hilos registrados, cinco héroes, partida en ejecución. |
| 17 | Pausa y reanudación | El reloj no avanza pausado y se reanuda correctamente. |
| 18 | Reinicio | Estado y resultado reiniciados tras `stop()` + `start()`. |
| 19 | Cancelación | Un hilo esperando en la estación se cancela con `stop_source`. |
| 20 | Victoria | El jefe cae y el resultado es `Victory`. |
| 21 | Derrota | Con `passiveHeroes = true`, los cinco héroes caen y el resultado es `Defeat`. |
| 22 | Persistencia CSV | Archivos creados, partida guardada y cinco personajes recuperados. |
| 23 | Recuperación del historial | Nueva instancia lee el CSV y exporta estadísticas. |
| 24 | Finalización segura de hilos | Apagado ordenado sin bloqueos. |
| 25 | Cierre durante una batalla | `stop()` en pleno combate termina sin fugas ni esperas. |
| 26 | Ejecución consecutiva de partidas | Múltiples sesiones secuenciales estables. |
| 27 | Recursos agotados | Pociones y estación bajo presión. |
| 28 | Prevención de duplicación de objetos | Cada recompensa se entrega una sola vez. |
| 29 | Configuraciones inválidas | `sanitized()` acota todos los parámetros. |
| 30 | Pruebas de estrés concurrente | Muchos hilos y operaciones simultáneas sin fallos. |

---

## Notas sobre pruebas sensibles

- **Prueba 14:** la cola se crea con capacidad 128 para que los 100 mensajes quepan sin aplicar la política de descarte del mensaje más antiguo.
- **Prueba 15:** los experimentos 1 y 2 unen explícitamente sus hilos (`join()` / `vector::clear()`) antes de leer contadores y logs; así se evita leer resultados mientras los hilos aún están terminando.
- **Prueba 21:** usa `GameConfiguration::passiveHeroes = true`. Es un modo de demostración que garantiza una derrota real por ataques del jefe, sin depender del equilibrio aleatorio de la IA.
- **Prueba 22:** `CsvRepository::loadMatches()` consolida ids repetidos y conserva el último bloque de cinco personajes. Esto hace la prueba independiente de ejecuciones anteriores.

---

## Añadir una prueba

1. Añadir `runTest("NN Nombre", [](int& checks){ ... });` en `tests/test_battlesync.cpp`.
2. Usar la macro `CHECK(condicion, "mensaje")`.
3. Recompilar `battlesync_tests` y ejecutar CTest.

La macro incrementa `checks` y `failures`; una prueba sin verificaciones también cuenta como fallo.
