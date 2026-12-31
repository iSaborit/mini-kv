#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>

#include "mini_kv/kv_store.hpp"

int main() {
    constexpr int kOps = 100000;
    constexpr std::size_t kCapacity = 5000;
    constexpr int kKeySpace = 10000;

    mini_kv::KvStore kv(kCapacity);
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> op_dist(0, 99);
    std::uniform_int_distribution<int> key_dist(0, kKeySpace - 1);
    std::uniform_int_distribution<int> ttl_dist(1, 500);

    const auto start = std::chrono::steady_clock::now();

    int64_t now = 0;
    for (int i = 0; i < kOps; ++i) {
        if (i % 100 == 0) {
            ++now;
        }
        const int op = op_dist(rng);
        const std::string key = "k" + std::to_string(key_dist(rng));

        if (op < 45) {
            kv.get(key, now);
        } else if (op < 85) {
            if (op % 2 == 0) {
                kv.set(key, "val", now, ttl_dist(rng));
            } else {
                kv.set(key, "val", now);
            }
        } else {
            kv.del(key, now);
        }
    }

    const auto end = std::chrono::steady_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    const auto s = kv.stats();

    std::cout << "Benchmark: " << kOps << " ops in " << ms << " ms\n"
              << "  hits=" << s.hits << " misses=" << s.misses
              << " sets=" << s.sets << " dels=" << s.dels
              << " evict_lru=" << s.evictions_lru
              << " evict_ttl=" << s.evictions_ttl << '\n';
    return 0;
}
