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

// One Object / ObjectInc entry after interpreting the following
// Visible / Delay / Revive lines.  Level_00 has e.g. 6 Barge entries in
// group 0 (Infantry Barges) and 6 in group 1 (Vehicle Barges).
struct LevelEntity {
    std::string objectType;
    int objectGroup = -1;
    bool visible = false;
    int delay = 0;
    bool revive = false;
};

struct LevelPlan {
    int ammo = 0;       // Ammo[0]: machine-gun bullets
    int ammoShells = 0; // Ammo[1]: cannon shells
    int ammoMissiles = 0; // Ammo[2]: missiles (parsed, not yet used)
    int time = 0;
    int aggression[4] = {0, 0, 0, 0};
    int artillery = 0;
    std::vector<LevelEntity> entities;
};

bool BuildLevelPlan(const LevelFile& file, LevelPlan& out, std::string& error);

// Parse a Beach Head 2000 mission file (Level_00 .. Level_60).
// The files are plain text with // and /* */ comments.  This parser keeps
// the original command stream so the port can map it to Switch engine state
// incrementally, without depending on the BH2002 object-number tables yet.
bool ParseLevel(const std::vector<std::uint8_t>& bytes, const std::string& name,
                LevelFile& out, std::string& error);

} // namespace bh2000
