# mini-kv

Motor Key-Value en memoria escrito en **C++17** con expulsión **LRU $O(1)$**, caducidad por **TTL** y persistencia **WAL** (Write-Ahead Log en texto plano).

## Inicio rápido

```bash
make build   # Compila build/mini_kv (-O2, -Wall -Wextra -Werror)
make test    # Compila y ejecuta tests/test_kv_store.cpp con ASan + UBSan
make bench   # Ejecuta benchmark de 100k operaciones (sin sanitizers)
make clean   # Limpia build/
```

También incluye `CMakeLists.txt` si prefieres compilar con CMake:

```bash
cmake -S . -B build && cmake --build build
ctest --test-dir build --output-on-failure
```

## Uso de la CLI

```bash
./build/mini_kv --capacity 1000 --wal data.wal
```

Comandos soportados (ver especificación completa en [SPEC.md](SPEC.md)):

```text
SET <key> <value> [ttl_sec]
GET <key>
DEL <key>
EXISTS <key>
SIZE
STATS
COMPACT
TICK <seconds>
HELP
QUIT
```

## Estructura

```text
mini-kv/
├── CMakeLists.txt
├── Makefile
├── README.md
├── SPEC.md                 # Especificación completa
├── include/mini_kv/
│   ├── cli.hpp             # Interfaz de la CLI (parser + loop)
│   └── kv_store.hpp        # Interfaz pública + estructuras internas
├── src/
│   ├── cli.cpp             # Implementación de la CLI
│   ├── kv_store.cpp        # Motor KvStore (CRUD, LRU, TTL, WAL)
│   └── main.cpp            # Arranque con flags --capacity / --wal
└── tests/
    ├── test_kv_store.cpp   # Suite de tests unitarios (ASan + UBSan)
    └── bench_kv_store.cpp  # Benchmark (100k ops mixtas)
```

## Diseño y rendimiento

- **Acceso $O(1)$ promedio:** `std::unordered_map` mapea cada clave a su iterador en la lista LRU.
- **LRU $O(1)$:** `std::list` con `splice` para refrescar uso reciente sin invalidar iteradores ni copiar valores.
- **TTL:** `std::priority_queue` (min-heap) con *lazy deletion* para expiraciones en orden cronológico y borde inclusivo (`now_sec >= expire_at`).
- **WAL en texto plano:** registro en modo *append* (`SET` / `DEL`), recuperación determinista en `load_wal` y compactación atómica mediante archivo temporal + `std::rename`.
- **Verificación:** los 6 tests unitarios pasan con `-Wall -Wextra -Werror -Wpedantic` + ASan/UBSan.
- **Benchmark (`make bench`):** `100000 ops in 43 ms` (objetivo: `< 200 ms`).
