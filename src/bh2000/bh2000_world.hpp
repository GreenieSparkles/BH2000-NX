#pragma once

#include <map>
#include <string>
#include <vector>

namespace bh2000 {

struct WorldBatch {
    int textureIndex = -1;
    std::vector<float> verts; // 12 floats per vertex: xyz nxnynz uv rgba
};

struct WorldData {
    std::vector<WorldBatch> staticBatches; // Sky, NewTerrain, MyBunker (world coordinates)
    std::vector<WorldBatch> bargeBatches;  // Barge1A in local coordinates (moved by game)
    std::vector<WorldBatch> gunMgBatches;    // Gun Mount, local coords (first-person overlay)
    std::vector<WorldBatch> gunCannonBatches; // Canon, local coords (first-person overlay)
    // Level_00 unit types: Barge, Tank, APC, Bomber, Jet, Helicopter1,
    // Helicopter2, C130.  All are local-coordinate model templates.
    std::map<std::string, std::vector<WorldBatch>> unitBatches;
};

// Parse BH2000's Beachhead.3D with the BeachLattice model parser and build
// GLES-ready triangle batches.  The static batches carry world-space positions;
// the barge stays local so the game can move it toward the player.
bool LoadBh2000World(const std::string& beachheadDataDir, WorldData& out, std::string& error);

} // namespace bh2000
