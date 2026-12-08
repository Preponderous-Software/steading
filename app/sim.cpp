// steading-sim: run the colony headless and print one JSON line.
//
//   steading-sim [--seed N] [--size N] [--settlers N] [--max N] [--ticks N] [--map DIR]
//
// Prints the final state summary, the state fingerprint and the tick rate. Used
// for quick checks and as the rules half of the benchmark.
#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <string>

#include "colony/generate.h"
#include "colony/realmap.h"
#include "colony/systems.h"

using namespace steading;

int main(int argc, char** argv) {
    GenParams p;
    long ticks = 1000;
    std::string map;  // a world package directory (docs/WORLD_PACKAGE.md)
    for (int i = 1; i < argc; ++i) {
        auto next = [&](const char* flag) -> long {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "%s needs a value\n", flag);
                std::exit(2);
            }
            const char* v = argv[++i];
            char* end = nullptr;
            const long n = std::strtol(v, &end, 10);
            if (end == v || *end != '\0') {
                std::fprintf(stderr, "steading-sim: %s needs a number, got \"%s\"\n", flag, v);
                std::exit(2);
            }
            return n;
        };
        const std::string a = argv[i];
        if (a == "--seed") p.seed = static_cast<uint64_t>(next("--seed"));
        else if (a == "--size") p.width = p.height = static_cast<int32_t>(next("--size"));
        else if (a == "--settlers") p.settlers = static_cast<int32_t>(next("--settlers"));
        else if (a == "--max") p.maxSettlers = static_cast<int32_t>(next("--max"));
        else if (a == "--ticks") ticks = next("--ticks");
        else if (a == "--map") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "--map needs a value\n");
                return 2;
            }
            map = argv[++i];
        }
        else {
            std::fprintf(stderr, "usage: steading-sim [--seed N] [--size N] [--settlers N] [--max N] [--ticks N] [--map DIR]\n");
            return 2;
        }
    }
    Colony c;
    if (map.empty()) {
        try {
            c = generate(p);
        } catch (const std::invalid_argument& e) {  // a map under 8x8 or a negative settler count
            std::fprintf(stderr, "steading-sim: %s\n", e.what());
            return 2;
        }
    } else {
        MapPackage pkg;
        std::string err;
        if (!readMapPackage(map, pkg, &err)) {
            std::fprintf(stderr, "steading-sim: map: %s\n", err.c_str());
            return 1;
        }
        try {
            c = importMap(pkg, p);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "steading-sim: map: %s\n", e.what());
            return 1;
        }
        p.width = c.grid.w;
    }
    Derived d = derive(c);
    const Stats s;
    const auto t0 = std::chrono::steady_clock::now();
    for (long t = 0; t < ticks; ++t) tick(c, d, s);
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const char* out[] = {"playing", "won", "lost"};
    std::printf("{\"seed\":%" PRIu64 ",\"size\":%d,\"ticks\":%ld,\"settlers\":%zu,\"buildings\":%zu,"
                "\"wood\":%" PRId64 ",\"stone\":%" PRId64 ",\"food\":%" PRId64 ",\"outcome\":\"%s\","
                "\"fingerprint\":\"%016" PRIx64 "\",\"ticks_per_s\":%.1f}\n",
                p.seed, p.width, ticks, c.settlers.size(), c.buildings.size(), c.globals.wood, c.globals.stone,
                c.globals.food, out[static_cast<int>(outcome(c))], fingerprint(c), sec > 0 ? static_cast<double>(ticks) / sec : 0.0);
    return 0;
}
