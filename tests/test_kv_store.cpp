#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>

#include "mini_kv/kv_store.hpp"

using mini_kv::KvStore;

namespace {

[[maybe_unused]] void test_basic_crud() {
    KvStore kv(0);
    assert(!kv.get("a", 0).has_value());
    assert(kv.set("a", "1", 0));
    assert(kv.get("a", 0) == "1");
    assert(kv.exists("a", 0));
    assert(kv.size(0) == 1);

    assert(kv.set("a", "2", 0));
    assert(kv.get("a", 0) == "2");
    assert(kv.size(0) == 1);

    assert(kv.del("a", 0));
    assert(!kv.del("a", 0));
    assert(!kv.get("a", 0).has_value());
    assert(kv.size(0) == 0);
    std::cout << "[PASS] test_basic_crud\n";
}

[[maybe_unused]] void test_lru_eviction_and_refresh() {
    KvStore kv(2);
    assert(kv.set("a", "1", 0));
    assert(kv.set("b", "2", 0));
    // Refresca "a" -> ahora "b" es la LRU
    assert(kv.get("a", 0) == "1");
    assert(kv.set("c", "3", 0));
    assert(kv.get("a", 0) == "1");
    assert(!kv.get("b", 0).has_value());
    assert(kv.get("c", 0) == "3");
    assert(kv.stats().evictions_lru == 1);
    std::cout << "[PASS] test_lru_eviction_and_refresh\n";
}

[[maybe_unused]] void test_ttl_and_update_expiry() {
    KvStore kv(0);
    assert(!kv.set("bad", "x", 10, 0));    // ttl == 0 -> no se guarda
    assert(!kv.set("bad2", "x", 10, -5));  // ttl < 0  -> no se guarda

    assert(kv.set("k", "v1", 10, 5));  // expira en t=15
    assert(kv.get("k", 14) == "v1");
    // Actualizar TTL antes de que venza -> nueva expiración t=30
    assert(kv.set("k", "v2", 14, 16));
    assert(kv.evict_expired(15) == 0);  // el item viejo NO debe borrar v2
    assert(kv.get("k", 15) == "v2");
    assert(kv.get("k", 29) == "v2");
    assert(!kv.get("k", 30).has_value());  // borde inclusivo t == expire_at
    std::cout << "[PASS] test_ttl_and_update_expiry\n";
}

[[maybe_unused]] void test_overwrite_ttl_with_persistent() {
    KvStore kv(0);
    assert(kv.set("k", "temp", 0, 10));
    assert(kv.set("k", "forever", 5));  // sin TTL
    assert(kv.evict_expired(100) == 0);
    assert(kv.get("k", 100) == "forever");
    std::cout << "[PASS] test_overwrite_ttl_with_persistent\n";
}

[[maybe_unused]] void test_expired_frees_slot_before_lru() {
    KvStore kv(2);
    assert(kv.set("exp", "1", 0, 5));
    assert(kv.set("live", "2", 0));
    // En t=5 "exp" expira -> insertar "new" NO debe expulsar "live" por LRU
    assert(kv.set("new", "3", 5));
    assert(!kv.get("exp", 5).has_value());
    assert(kv.get("live", 5) == "2");
    assert(kv.get("new", 5) == "3");
    assert(kv.stats().evictions_lru == 0);
    std::cout << "[PASS] test_expired_frees_slot_before_lru\n";
}

[[maybe_unused]] void test_wal_roundtrip_and_compact() {
    const std::string path = "/tmp/mini_kv_test.wal";
    std::remove(path.c_str());

    {
        KvStore kv(10);
        assert(kv.enable_wal(path));
        assert(kv.set("a", "1", 0));
        assert(kv.set("b", "2", 0, 10));  // expira en t=10
        assert(kv.set("c", "3", 0));
        assert(kv.del("c", 0));
    }

    {
        KvStore kv(10);
        assert(kv.load_wal(path, 10));
        assert(kv.get("a", 10) == "1");
        assert(!kv.get("b", 10).has_value());  // expirada
        assert(!kv.get("c", 10).has_value());  // borrada
        assert(kv.size(10) == 1);
        assert(kv.compact_wal(path, 10));
    }

    std::remove(path.c_str());
    std::cout << "[PASS] test_wal_roundtrip_and_compact\n";
}

}  // namespace

int main() {
    // Descomenta cada bloque conforme vayas implementando src/kv_store.cpp:
    test_basic_crud();
    test_lru_eviction_and_refresh();
    test_ttl_and_update_expiry();
    test_overwrite_ttl_with_persistent();
    test_expired_frees_slot_before_lru();
    test_wal_roundtrip_and_compact();

    std::cout << "Template listo. Descomenta los tests en tests/test_kv_store.cpp para empezar.\n";
    return 0;
}
