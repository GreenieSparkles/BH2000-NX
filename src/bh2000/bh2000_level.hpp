#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bh2000 {

struct LevelCommand {
    std::string name;
    std::vector<int> args;
    std::string objectType; // only used by "Object"
};

struct LevelFile {
    std::vector<LevelCommand> commands;
};

// Parse a Beach Head 2000 mission file (Level_00 .. Level_60).
// The files are plain text with // and /* */ comments.  This parser keeps
// the original command stream so the port can map it to Switch engine state
// incrementally, without depending on the BH2002 object-number tables yet.
bool ParseLevel(const std::vector<std::uint8_t>& bytes, const std::string& name,
                LevelFile& out, std::string& error);

} // namespace bh2000
