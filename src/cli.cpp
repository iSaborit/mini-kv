#include "mini_kv/cli.hpp"

#include <sstream>
#include <string>

namespace mini_kv {

int run_cli(KvStore& store,
            std::istream& in,
            std::ostream& out,
            const std::string& wal_path,
            int64_t initial_time) {
    int64_t now = initial_time;
    std::string line;

    while (std::getline(in, line)) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) {
            continue;  // línea vacía
        }

        if (cmd == "SET") {
            std::string key, value;
            int64_t ttl = 0;
            if (!(iss >> key >> value)) {
                out << "ERR usage: SET <key> <value> [ttl_sec]\n";
                continue;
            }
            bool ok = false;
            if (iss >> ttl) {
                ok = store.set(key, value, now, ttl);
            } else {
                ok = store.set(key, value, now);
            }
            out << (ok ? "OK" : "EXPIRED") << '\n';
        } else if (cmd == "GET") {
            std::string key;
            if (!(iss >> key)) {
                out << "ERR usage: GET <key>\n";
                continue;
            }
            auto val = store.get(key, now);
            out << (val ? *val : "(nil)") << '\n';
        } else if (cmd == "DEL") {
            std::string key;
            if (!(iss >> key)) {
                out << "ERR usage: DEL <key>\n";
                continue;
            }
            out << (store.del(key, now) ? 1 : 0) << '\n';
        } else if (cmd == "EXISTS") {
            std::string key;
            if (!(iss >> key)) {
                out << "ERR usage: EXISTS <key>\n";
                continue;
            }
            out << (store.exists(key, now) ? 1 : 0) << '\n';
        } else if (cmd == "SIZE") {
            out << store.size(now) << '\n';
        } else if (cmd == "STATS") {
            const Stats s = store.stats();
            out << "size=" << s.current_size
                << " cap=" << s.capacity
                << " hits=" << s.hits
                << " misses=" << s.misses
                << " sets=" << s.sets
                << " dels=" << s.dels
                << " evict_lru=" << s.evictions_lru
                << " evict_ttl=" << s.evictions_ttl
                << '\n';
        } else if (cmd == "COMPACT") {
            if (wal_path.empty()) {
                out << "ERR no_wal\n";
            } else {
                out << (store.compact_wal(wal_path, now) ? "OK" : "ERR compact_failed") << '\n';
            }
        } else if (cmd == "TICK") {
            int64_t delta = 0;
            if (!(iss >> delta) || delta < 0) {
                out << "ERR negative_tick\n";
                continue;
            }
            now += delta;
            store.evict_expired(now);
            out << "TIME " << now << '\n';
        } else if (cmd == "HELP") {
            out << "Commands: SET GET DEL EXISTS SIZE STATS COMPACT TICK HELP QUIT\n";
        } else if (cmd == "QUIT") {
            out << "BYE\n";
            return 0;
        } else {
            out << "ERR unknown_command " << cmd << '\n';
        }
    }

    return 0;
}

}  // namespace mini_kv
