# Cahier des Charges — `mini-kv`

## 1. Objetivo

Construir desde cero en **C++17** un almacén clave-valor (*Key-Value store*) en memoria, limpio, modular y testeado, que combine:

1. Acceso rápido por clave en **$O(1)$ promedio**.
2. Política de expulsión **LRU** (*Least Recently Used*) en **$O(1)$**.
3. Caducidad por **TTL** (*Time To Live*) con tiempo determinista inyectado (`now_sec`).
4. Persistencia simple tipo **WAL** (*Write-Ahead Log*) en texto plano para recuperar el estado tras reiniciar.
5. Interfaz de línea de comandos (`stdin` → `stdout`) y batería de tests + benchmark.

> Tú decides **qué estructuras de datos, invariantes y estrategias internas** usar para cumplir la especificación y los objetivos de complejidad.

---

## 2. Reglas de dominio y semántica exacta

### 2.1 Tiempo (`now_sec`)
- Todas las operaciones de `KvStore` reciben `int64_t now_sec` (segundos).
- Así **no necesitas `sleep`** en los tests: puedes probar TTL largos en milisegundos.
- En la CLI, `main` mantiene un reloj lógico (`current_time`) que empieza en `0` y avanza con `TICK <seconds>`.

### 2.2 Expiración (TTL)
- `ttl_sec = std::nullopt`: la clave **no expira**.
- `ttl_sec > 0`: la clave expira en `now_sec + ttl_sec`.
- **Regla de borde inclusivo:** una clave está expirada cuando `now_sec >= expire_at`.
- **Caso `ttl_sec <= 0`:** la clave **no se almacena** (y si ya existía, se elimina) y `set(...)` devuelve `false`.
- Al sobrescribir una clave existente con `set`, su nueva expiración reemplaza por completo a la anterior (si el nuevo TTL es `std::nullopt`, pasa a no expirar; si tiene un nuevo TTL mayor o menor, **la expiración antigua no debe afectarle**).
- Si se borra una clave con `del` y luego se vuelve a crear con la misma `key`, la expiración antigua **no debe afectar a la nueva clave**.
- `get`, `del`, `exists` y `size` nunca deben tratar una clave expirada como viva.
- `evict_expired(now_sec)` expulsa todas las claves vencidas hasta `now_sec` y devuelve cuántas claves vivas eliminó.

### 2.3 Capacidad y LRU
- `capacity == 0`: capacidad ilimitada (no hay expulsión LRU).
- `capacity > 0`: el número de claves **vivas** nunca supera `capacity`.
- Al insertar una clave nueva cuando el almacén está lleno:
  1. Primero deben liberarse las claves expiradas hasta `now_sec`.
  2. Si aun así se sigue en `capacity`, se expulsa la clave **menos recientemente usada (LRU)** e incrementa `evictions_lru`.
- **Qué cuenta como uso reciente (refresca LRU):**
  - `get` exitoso de una clave viva.
  - `set` que actualiza una clave existente (viva).
- **Qué NO refresca LRU:**
  - `exists`
  - `get` fallido (inexistente o expirada).

### 2.4 Estadísticas (`Stats`)
- `hits`: `get` que encuentra una clave viva.
- `misses`: `get` donde la clave no existe o ya expiró.
- `sets`: `set` aceptados (excluye `ttl_sec <= 0`).
- `dels`: `del` que eliminan efectivamente una clave viva.
- `evictions_lru`: claves expulsadas por límite de capacidad.
- `evictions_ttl`: claves expiradas eliminadas.
- `current_size`: número actual de entradas en memoria.
- `capacity`: capacidad configurada.

### 2.5 Persistencia WAL (texto plano)
Formato sugerido de archivo (una instrucción por línea):

```text
SET <key> <value> <expire_at>
DEL <key>
```

- `<expire_at>` es `-1` si no expira, o un entero `>= 0` (timestamp absoluto).
- Limitación aceptada para v1: `<key>` y `<value>` no contienen espacios ni saltos de línea.
- `load_wal(path, now_sec)`:
  - Si el archivo no existe, devuelve `true` (arranque en frío válido).
  - Reconstruye el estado exacto en `now_sec`, ignorando claves ya vencidas y respetando `DEL` posteriores a un `SET`.
  - No debe duplicar líneas en el WAL mientras se recarga.
- `enable_wal(path)`: abre el archivo en modo `append` para registrar futuros `SET`/`DEL` exitosos.
- `compact_wal(path, now_sec)`: reescribe el archivo de forma segura (sin corromperlo si algo falla a mitad) dejando solo una entrada por cada clave viva.

---

## 3. Protocolo CLI (`stdin` → `stdout`)

Cada línea de `stdin` produce exactamente una respuesta en `stdout` (excepto líneas vacías):

| Comando | Salida esperada |
| :--- | :--- |
| `SET <key> <value>` | `OK` |
| `SET <key> <value> <ttl_sec>` | `OK` si `ttl_sec > 0`, `EXPIRED` si `ttl_sec <= 0` |
| `GET <key>` | `<value>` si existe y vive, `(nil)` si no |
| `DEL <key>` | `1` si se borró una clave viva, `0` si no existía / expiró |
| `EXISTS <key>` | `1` si existe y vive, `0` si no |
| `SIZE` | entero con claves vivas |
| `STATS` | `size=... cap=... hits=... misses=... sets=... dels=... evict_lru=... evict_ttl=...` |
| `COMPACT` | `OK` o `ERR no_wal` si no hay WAL activo |
| `TICK <delta_sec>` | `TIME <nuevo_now>` (rechaza `delta_sec < 0` con `ERR negative_tick`) |
| `HELP` | lista breve de comandos |
| `QUIT` | `BYE` y termina con código 0 |
| Comando inválido / args faltantes | `ERR <motivo>` |

---

## 4. Objetivos de complejidad

| Operación | Complejidad objetivo |
| :--- | :--- |
| `get` | $O(1)$ promedio |
| `del` | $O(1)$ promedio |
| `exists` | $O(1)$ promedio |
| `set` (sin TTL) | $O(1)$ promedio |
| `set` (con TTL) | $O(\log N)$ amortizado |
| `evict_expired` | $O(K \log N)$ siendo $K$ el número de expiraciones pendientes vencidas |
| `compact_wal` | $O(N)$ |

Benchmark objetivo (`make bench`): **100 000 operaciones mixtas en < 200 ms** (sin sanitizers, `-O2`).

---

## 5. Preguntas de diseño (antes de escribir código)

Tómate 20–30 minutos con papel/pizarra y responde por tu cuenta:

1. ¿Qué estructura te da búsqueda por clave en $O(1)$?
2. ¿Cómo mantienes el orden LRU y mueves un elemento al frente en $O(1)$ **sin invalidar referencias** al insertar o borrar otros?
3. ¿Cómo encuentras la próxima clave a expirar sin recorrer todo el mapa en cada `evict_expired`?
4. Si una clave cambia de TTL o se borra antes de vencer, ¿cómo evitas que su expiración antigua borre por error una versión nueva?
5. ¿Qué invariantes deben cumplirse **siempre** entre tus estructuras al terminar cada método público?

---

## 6. Casos límite obligatorios

- [ ] `SET` / `GET` / `DEL` básico y clave inexistente.
- [ ] Sobrescribir clave existente actualiza valor y refresca posición LRU.
- [ ] `GET` refresca LRU; `EXISTS` no lo refresca.
- [ ] Capacidad 1: cada nueva clave expulsa a la anterior.
- [ ] Capacidad 0: ilimitado (no expulsa nunca).
- [ ] `SET` con `ttl_sec == 0` y `ttl_sec < 0`: no almacena y si la clave existía la borra.
- [ ] Expiración exacta en el borde: `now == expire_at - 1` (viva) vs `now == expire_at` (expirada).
- [ ] Actualizar TTL de una clave: la expiración anterior **no** borra la nueva versión.
- [ ] Sobrescribir clave con TTL por una sin TTL: no debe expirar después.
- [ ] `DEL` de clave con TTL + `SET` de la misma clave: la expiración anterior no afecta a la nueva.
- [ ] Clave expirada libera espacio antes de expulsar por LRU una clave viva.
- [ ] `load_wal` ignora claves ya expiradas respecto a `now_sec`.
- [ ] `load_wal` respeta `DEL` posteriores a un `SET`.
- [ ] `compact_wal` reduce el archivo y conserva exactamente las claves vivas.
- [ ] `make test` pasa con **ASan + UBSan** sin warnings ni leaks.
