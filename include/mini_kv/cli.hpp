#pragma once

#include <cstdint>
#include <istream>
#include <ostream>
#include <string>

#include "mini_kv/kv_store.hpp"

namespace mini_kv {

// Procesa comandos línea a línea desde `in` y escribe respuestas en `out`.
// Devuelve 0 al terminar normalmente (EOF o QUIT).
int run_cli(KvStore& store,
            std::istream& in,
            std::ostream& out,
            const std::string& wal_path = "",
            int64_t initial_time = 0);

}  // namespace mini_kv
