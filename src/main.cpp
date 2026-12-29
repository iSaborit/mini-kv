#include <cstddef>
#include <iostream>
#include <string>

#include "mini_kv/cli.hpp"
#include "mini_kv/kv_store.hpp"

int main(int argc, char *argv[]) {
    std::size_t capacity = 0;
    std::string wal_path;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--capacity" && i + 1 < argc) {
            capacity = static_cast<std::size_t>(std::stoull(argv[++i]));
        } else if (arg == "--wal" && i + 1 < argc) {
            wal_path = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: mini_kv [--capacity N] [--wal path]\n";
            return 0;
        } else {
            std::cerr << "Unknown argument: " << arg << '\n';
            return 1;
        }
    }

    mini_kv::KvStore store(capacity);
    if (!wal_path.empty()) {
        if (!store.load_wal(wal_path, 0)) {
            std::cerr << "Failed to load WAL: " << wal_path << '\n';
            return 1;
        }
        if (!store.enable_wal(wal_path)) {
            std::cerr << "Failed to open WAL for append: " << wal_path << '\n';
            return 1;
        }
    }

    return mini_kv::run_cli(store, std::cin, std::cout, wal_path, 0);
}
