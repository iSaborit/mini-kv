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
├── SPEC.md                 # Cahier des charges completo
├── include/mini_kv/
│   ├── cli.hpp             # Interfaz de la CLI (parser + loop)
│   └── kv_store.hpp        # Interfaz pública + invariantes de datos
├── src/
│   ├── cli.cpp             # Esqueleto de CLI
│   ├── kv_store.cpp        # TODO: tu implementación
│   └── main.cpp            # Arranque con flags --capacity / --wal
└── tests/
    ├── test_kv_store.cpp   # Casos límite obligatorios
    └── bench_kv_store.cpp  # Stress test (100k ops)
```

## Estado actual

Este repositorio es una **plantilla compilable** con la interfaz definida y los cuerpos marcados con `TODO`. Empieza leyendo [SPEC.md](SPEC.md) y ve habilitando los tests en `tests/test_kv_store.cpp` a medida que completas cada hito.
