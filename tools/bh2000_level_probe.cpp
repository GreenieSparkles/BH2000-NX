#include "bh2000/bh2000_level.hpp"

#include <cstdio>
#include <fstream>
#include <map>
#include <string>
#include <vector>

static bool ReadAll(const std::string& path, std::vector<std::uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <beachhead-data-directory>\n", argv[0]);
        return 2;
    }
    const std::string base = argv[1];
    std::map<std::string, int> objectTypes;
    std::map<std::string, int> commands;
    int okCount = 0;
    for (int level = 0; level <= 60; ++level) {
        char name[32];
        std::snprintf(name, sizeof(name), "Level_%02d", level);
        std::vector<std::uint8_t> bytes;
        const std::string path = base + "/" + name;
        if (!ReadAll(path, bytes)) {
            std::printf("MISSING %s\n", name);
            continue;
        }
        bh2000::LevelFile lf;
        std::string error;
        if (!bh2000::ParseLevel(bytes, name, lf, error)) {
            std::printf("FAIL %s: %s\n", name, error.c_str());
            continue;
        }
        ++okCount;
        for (const auto& c : lf.commands) {
            commands[c.name]++;
            if (!c.objectType.empty()) objectTypes[c.objectType]++;
        }
    }
    std::printf("parsed %d/61 levels\n", okCount);
    std::printf("object types:\n");
    for (const auto& [k, v] : objectTypes) std::printf("  %-12s %d\n", k.c_str(), v);
    std::printf("commands:\n");
    for (const auto& [k, v] : commands) std::printf("  %-12s %d\n", k.c_str(), v);
    return okCount == 61 ? 0 : 1;
}
