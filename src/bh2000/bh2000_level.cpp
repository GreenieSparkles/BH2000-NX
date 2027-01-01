#include "bh2000_level.hpp"

#include <cctype>
#include <cstdlib>

namespace bh2000 {

namespace {

static std::string StripComments(const std::vector<std::uint8_t>& bytes) {
    std::size_t off = 0;
    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
        off = 3;
    std::string out;
    out.reserve(bytes.size() - off);
    const std::size_t n = bytes.size();
    for (std::size_t i = off; i < n;) {
        if (i + 1 < n && bytes[i] == '/' && bytes[i + 1] == '/') {
            i += 2;
            while (i < n && bytes[i] != '\n' && bytes[i] != '\r') ++i;
        } else if (i + 1 < n && bytes[i] == '/' && bytes[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(bytes[i] == '*' && bytes[i + 1] == '/')) ++i;
            if (i + 1 < n) i += 2;
            out.push_back(' ');
        } else {
            out.push_back(static_cast<char>(bytes[i++]));
        }
    }
    return out;
}

static void SplitWords(const std::string& line, std::vector<std::string>& out) {
    out.clear();
    std::size_t i = 0, n = line.size();
    while (i < n) {
        while (i < n && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        if (i >= n) break;
        std::size_t s = i;
        while (i < n && !std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        out.emplace_back(line.substr(s, i - s));
    }
}

static int ArgCount(const std::string& cmd) {
    if (cmd == "Ammo") return 3;
    if (cmd == "Time" || cmd == "Artillery" || cmd == "Visible" || cmd == "Delay" ||
        cmd == "Revive") return 1;
    if (cmd == "Aggression") return 4;
    if (cmd == "ObjectInc" || cmd == "End") return 0;
    return -1;
}

} // namespace

bool ParseLevel(const std::vector<std::uint8_t>& bytes, const std::string& name,
                LevelFile& out, std::string& error) {
    out.commands.clear();
    error.clear();
    if (bytes.size() > 1048576) {
        error = name + ": mission file is too large";
        return false;
    }
    std::string clean = StripComments(bytes);

    bool gotEnd = false;
    bool gotAmmo = false;
    bool gotAggression = false;
    std::size_t pos = 0;
    std::vector<std::string> words;
    while (pos <= clean.size()) {
        std::size_t nl = clean.find_first_of("\r\n", pos);
        if (nl == std::string::npos) nl = clean.size();
        const std::string line = clean.substr(pos, nl - pos);
        if (nl < clean.size()) {
            if (clean[nl] == '\r' && nl + 1 < clean.size() && clean[nl + 1] == '\n') pos = nl + 2;
            else pos = nl + 1;
        } else {
            pos = clean.size() + 1;
        }
        SplitWords(line, words);
        if (words.empty()) continue;
        const std::string cmd = words[0];
        if (cmd == "Object") {
            if (words.size() < 2) {
                error = name + ": Object without type";
                return false;
            }
            LevelCommand lc;
            lc.name = cmd;
            lc.objectType = words[1];
            out.commands.push_back(std::move(lc));
            continue;
        }
        if (cmd == "End") {
            gotEnd = true;
            out.commands.push_back({cmd, {}, {}});
            break;
        }
        const int argc = ArgCount(cmd);
        if (argc < 0) {
            error = name + ": unknown mission command: " + cmd;
            return false;
        }
        LevelCommand lc;
        lc.name = cmd;
        lc.args.resize(static_cast<std::size_t>(argc), 0);
        for (int a = 0; a < argc; ++a) {
            // BH2000 has a few lines such as "Visible" with an empty value
            // (e.g. Level_14 line 99).  The original line parser effectively
            // reads atoi("") == 0; keep that behavior instead of consuming the
            // next line's command.
            if (static_cast<std::size_t>(a + 1) >= words.size()) break;
            const std::string& t = words[static_cast<std::size_t>(a + 1)];
            char* endp = nullptr;
            long v = std::strtol(t.c_str(), &endp, 10);
            if (!endp || *endp != '\0') {
                error = name + ": " + cmd + " invalid integer: " + t;
                return false;
            }
            lc.args[static_cast<std::size_t>(a)] = static_cast<int>(v);
        }
        if (cmd == "Ammo") gotAmmo = true;
        if (cmd == "Aggression") gotAggression = true;
        out.commands.push_back(std::move(lc));
    }
    if (!gotEnd) {
        error = name + ": missing End";
        return false;
    }
    if (!gotAmmo || !gotAggression) {
        error = name + ": missing Ammo or Aggression";
        return false;
    }
    return true;
}

bool BuildLevelPlan(const LevelFile& file, LevelPlan& out, std::string& error) {
    out = LevelPlan{};
    error.clear();
    int group = -1;
    std::string currentType;
    bool haveObject = false;
    for (const LevelCommand& c : file.commands) {
        if (c.name == "Ammo" && !c.args.empty()) {
            out.ammo = c.args[0];
            if (c.args.size() >= 2) out.ammoShells = c.args[1];
            if (c.args.size() >= 3) out.ammoMissiles = c.args[2];
        }
        else if (c.name == "Time" && !c.args.empty()) out.time = c.args[0];
        else if (c.name == "Aggression") {
            for (std::size_t i = 0; i < 4 && i < c.args.size(); ++i) out.aggression[i] = c.args[i];
        } else if (c.name == "Artillery" && !c.args.empty()) out.artillery = c.args[0];
        else if (c.name == "Object") {
            currentType = c.objectType;
            haveObject = true;
            ++group;
            LevelEntity e;
            e.objectType = currentType;
            e.objectGroup = group;
            out.entities.push_back(e);
        } else if (c.name == "ObjectInc") {
            if (!haveObject) {
                error = "ObjectInc before Object";
                return false;
            }
            LevelEntity e;
            e.objectType = currentType;
            e.objectGroup = group;
            out.entities.push_back(e);
        } else if (c.name == "Visible" || c.name == "Delay" || c.name == "Revive") {
            if (out.entities.empty()) continue;
            LevelEntity& e = out.entities.back();
            if (c.name == "Visible" && !c.args.empty()) e.visible = (c.args[0] != 0);
            else if (c.name == "Delay" && !c.args.empty()) e.delay = c.args[0];
            else if (c.name == "Revive" && !c.args.empty()) e.revive = (c.args[0] != 0);
        } else if (c.name == "End") {
            break;
        }
    }
    if (out.entities.empty()) {
        error = "level has no Object entries";
        return false;
    }
    return true;
}

} // namespace bh2000
