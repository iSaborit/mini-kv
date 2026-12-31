#include "mini_kv/kv_store.hpp"

#include <cstdio>
#include <cstdint>
#include <optional>
#include <utility>

namespace mini_kv {

KvStore::KvStore(std::size_t capacity) : capacity_(capacity) { stats_.capacity = capacity_; }

bool KvStore::set(const std::string &key, const std::string &value, int64_t now_sec,
                  std::optional<int64_t> ttl_sec) {
    if (ttl_sec.has_value() && *ttl_sec <= 0) {
        del(key, now_sec);
        return false;
    }

    std::optional<int64_t> expire_at = std::nullopt;
    if (ttl_sec.has_value()) {
        expire_at = now_sec + ttl_sec.value();
        pq_.emplace(expire_at.value(), key);
    }

    if (const auto it = index_.find(key); it != index_.end()) {
        it->second->expire_at = expire_at;
        it->second->value = value;
        lru_.splice(lru_.end(), lru_, it->second);
        stats_.sets++;
        if (wal_.is_open()) {
            wal_ << "SET " << key << ' ' << value << ' ' << expire_at.value_or(-1) << '\n';
            wal_.flush();
        }
        return true;
    }

    if (capacity_ > 0 && lru_.size() >= capacity_) {
        evict_expired(now_sec);
        if (lru_.size() >= capacity_) {
            index_.erase(lru_.front().key);
            lru_.pop_front();
            stats_.evictions_lru++;
        }
    }

    lru_.push_back({key, value, expire_at});
    index_.insert_or_assign(key, std::prev(lru_.end()));
    stats_.sets++;
    if (wal_.is_open()) {
        wal_ << "SET " << key << ' ' << value << ' ' << expire_at.value_or(-1) << '\n';
        wal_.flush();
    }
    return true;
}

std::optional<std::string> KvStore::get(const std::string &key, int64_t now_sec) {
    if (const auto it = index_.find(key);
        it != index_.end() &&
        (!it->second->expire_at.has_value() || *it->second->expire_at > now_sec)) {
        auto ret = it->second->value;
        lru_.splice(lru_.end(), lru_, it->second);
        stats_.hits++;
        return ret;
    }

    stats_.misses++;
    return std::nullopt;
}

bool KvStore::is_expired(const std::string &key, int64_t now_sec) {
    auto it = index_.find(key);
    if (it == index_.end()) return true;
    return it->second->expire_at.has_value() && *it->second->expire_at <= now_sec;
}

// Elimina key si existe y no ha expirado en now_sec. Devuelve true si borró una clave viva.
bool KvStore::del(const std::string &key, int64_t now_sec) {
    if (!is_expired(key, now_sec)) {
        auto it = index_.find(key);
        lru_.erase(it->second);
        index_.erase(it);
        stats_.dels++;
        if (wal_.is_open()) {
            wal_ << "DEL " << key << '\n';
            wal_.flush();
        }
        return true;
    }

    return false;
}

// Devuelve true si key existe y no ha expirado en now_sec.
// NO altera stats.hits / stats.misses ni el orden LRU.
bool KvStore::exists(const std::string &key, int64_t now_sec) {
    const auto &it = index_.find(key);
    if (it == index_.end()) return false;
    return it->second->expire_at == std::nullopt ? true : *it->second->expire_at > now_sec;
}

std::size_t KvStore::evict_expired(int64_t now_sec) {
    std::size_t evicted = 0;
    while (!pq_.empty() && pq_.top().first <= now_sec) {
        auto [expire_at, key] = pq_.top();
        pq_.pop();
        auto it = index_.find(key);
        if (it == index_.end() || it->second->expire_at != expire_at) continue;
        lru_.erase(it->second);
        index_.erase(it);
        ++evicted;
    }
    stats_.evictions_ttl += evicted;
    stats_.current_size = index_.size();
    return evicted;
}

// Devuelve el número de claves vivas en now_sec.
std::size_t KvStore::size(int64_t now_sec) {
    evict_expired(now_sec);
    return index_.size();
}

Stats KvStore::stats() const { return stats_; }

bool KvStore::enable_wal(const std::string &path) {
    if (wal_.is_open()) {
        wal_.close();
    }
    wal_.open(path, std::ios::app);
    return wal_.is_open();
}

bool KvStore::load_wal(const std::string &path, int64_t now_sec) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return true;
    }

    const bool was_open = wal_.is_open();
    if (was_open) {
        wal_.close();
    }

    std::string cmd;
    bool ok = true;
    while (in >> cmd) {
        if (cmd == "SET") {
            std::string key, val;
            int64_t exp = -1;
            if (!(in >> key >> val >> exp)) {
                ok = false;
                break;
            }
            if (exp == -1) {
                set(key, val, now_sec, std::nullopt);
            } else if (exp > now_sec) {
                set(key, val, now_sec, exp - now_sec);
            } else {
                del(key, now_sec);
            }
        } else if (cmd == "DEL") {
            std::string key;
            if (!(in >> key)) {
                ok = false;
                break;
            }
            del(key, now_sec);
        } else {
            ok = false;
            break;
        }
    }

    if (was_open) {
        wal_.open(path, std::ios::app);
    }
    return ok;
}

bool KvStore::compact_wal(const std::string &path, int64_t now_sec) {
    evict_expired(now_sec);

    const std::string tmp = path + ".tmp";
    std::ofstream out(tmp, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    for (const auto &entry : lru_) {
        out << "SET " << entry.key << ' ' << entry.value << ' ' << entry.expire_at.value_or(-1)
            << '\n';
    }
    out.flush();
    if (!out) {
        return false;
    }
    out.close();

    const bool was_open = wal_.is_open();
    if (was_open) {
        wal_.close();
    }
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        if (was_open) {
            wal_.open(path, std::ios::app);
        }
        return false;
    }
    if (was_open) {
        wal_.open(path, std::ios::app);
    }
    return true;
}

}  // namespace mini_kv
