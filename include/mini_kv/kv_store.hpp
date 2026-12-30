#pragma once

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <list>
#include <optional>
#include <queue>
#include <string>
#include <unordered_map>

namespace mini_kv {

struct Stats {
    uint64_t hits = 0;
    uint64_t misses = 0;
    uint64_t sets = 0;
    uint64_t dels = 0;
    uint64_t evictions_lru = 0;
    uint64_t evictions_ttl = 0;
    std::size_t current_size = 0;
    std::size_t capacity = 0;
};

class KvStore {
   public:
    // capacity == 0 -> capacidad ilimitada (sin expulsión LRU).
    explicit KvStore(std::size_t capacity = 0);
    ~KvStore() = default;

    // Evita copias accidentales si tus estructuras internas usan iteradores o recursos.
    KvStore(const KvStore &) = delete;
    KvStore &operator=(const KvStore &) = delete;
    KvStore(KvStore &&) = delete;
    KvStore &operator=(KvStore &&) = delete;

    // Inserta o actualiza key -> value.
    // - ttl_sec == std::nullopt: no expira.
    // - ttl_sec <= 0: no almacena (elimina si existía) y devuelve false.
    // - ttl_sec > 0: expira en now_sec + ttl_sec (borde inclusivo).
    bool set(const std::string &key, const std::string &value, int64_t now_sec,
             std::optional<int64_t> ttl_sec = std::nullopt);

    // Devuelve el valor si existe y no ha expirado en now_sec; refresca uso reciente (LRU).
    std::optional<std::string> get(const std::string &key, int64_t now_sec);

    // Elimina key si existe y no ha expirado en now_sec. Devuelve true si borró una clave viva.
    bool del(const std::string &key, int64_t now_sec);

    // Devuelve true si key existe y no ha expirado en now_sec.
    // NO altera stats.hits / stats.misses ni el orden LRU.
    bool exists(const std::string &key, int64_t now_sec);

    // Expulsa todas las claves expiradas en now_sec.
    // Devuelve cuántas claves vivas expiraron efectivamente.
    std::size_t evict_expired(int64_t now_sec);

    // Devuelve el número de claves vivas en now_sec.
    std::size_t size(int64_t now_sec);

    // Copia de estadísticas acumuladas.
    Stats stats() const;

    // --- Persistencia WAL ---

    // Abre/crea el archivo WAL para registrar futuros SET/DEL.
    bool enable_wal(const std::string &path);

    // Reconstruye el estado desde un WAL existente respecto a now_sec.
    // Si el archivo no existe, devuelve true (arranque limpio).
    bool load_wal(const std::string &path, int64_t now_sec);

    // Reescribe el WAL atómicamente con solo las claves vivas en now_sec.
    bool compact_wal(const std::string &path, int64_t now_sec);

   private:
    std::size_t capacity_ = 0;
    Stats stats_{};

    struct value {
        std::string key;
        std::string value;
        std::optional<int64_t> expire_at;
    };

    bool is_expired(const std::string &key, int64_t now_sec);

    std::unordered_map<std::string, std::list<value>::iterator> index_;
    std::list<value> lru_;

    using HeapItem = std::pair<int64_t, std::string>;  // (prio, tag)
    std::priority_queue<HeapItem, std::vector<HeapItem>, std::greater<HeapItem>> pq_;

    std::ofstream wal_;
};

}  // namespace mini_kv
