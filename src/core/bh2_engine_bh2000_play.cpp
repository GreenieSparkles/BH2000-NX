// BH2000 preview gameplay layer (transitional while the original
// VehicleManager/WeaponsManager are being ported).
//
// This module intentionally uses only the recovered BH2000 object-slot bases
// and BH2000's own LevelPlan data. It is NOT the old BH2002 manager path.
#include "bh2_engine.hpp"
#include "../bh2000/bh2000_level.hpp"
#include "../platform/fs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace bh2::core {
namespace {

struct Bh2000PreviewSpec {
    const char* name;
    int type;
    int baseSlot;
    int maxCount;
    float baseY;
    float centerY;
    float halfW;
    float halfH;
    float speed;
    float laneSpacing;
    bool air;
    int hp;
};

// Geometry object bases are from Beachhead16.exe ReadGroup; placement/hit
// boxes/movement rates are the values validated in the earlier BH2000 slice.
const Bh2000PreviewSpec kSpecs[] = {
    {"Barge",        0,  11, 12,    0.0f,   90.0f,  225.0f, 120.0f,  45.0f, 1000.0f, false, 3},
    {"Tank",         1,  37,  6,    0.0f,   70.0f,  140.0f,  90.0f,  25.0f, 1000.0f, false, 5},
    {"APC",          2,  61,  6,    0.0f,   70.0f,  100.0f,  90.0f,  30.0f, 1000.0f, false, 4},
    {"Bomber",       3,  73,  3, 2600.0f, 2820.0f, 1900.0f, 550.0f,  35.0f, 1600.0f, true,  8},
    {"Jet",          4,  76, 12, 3000.0f, 3080.0f,  450.0f, 200.0f,  90.0f, 1000.0f, true,  3},
    {"Helicopter1",  5,  88,  6, 1800.0f, 1690.0f,  160.0f, 160.0f,  50.0f,  900.0f, true,  4},
    {"Helicopter2",  6, 106,  3, 2200.0f, 2070.0f,  240.0f, 220.0f,  40.0f, 1000.0f, true,  6},
    {"C130",         7, 207,  1, 2400.0f, 2585.0f, 1350.0f, 350.0f,  30.0f, 1600.0f, true,  8},
};

const Bh2000PreviewSpec* FindSpec(const std::string& name) {
    for (const auto& s : kSpecs)
        if (name == s.name) return &s;
    return nullptr;
}

} // namespace

void Bh2Engine::InitBh2000PreviewGame() {
    Bh2000PreviewUnits.clear();
    Bh2000PreviewElapsedTicks = 0;
    Bh2000PreviewTimeLeftMs = 120000;
    Bh2000PreviewTotal = 0;
    Bh2000PreviewKills = 0;
    Bh2000PreviewEscaped = 0;
    Bh2000PreviewScore = 0;
    Bh2000PreviewMaxDelayTicks = 0;
    Bh2000PreviewVictory = false;
    Bh2000PreviewWeapon = 0;
    Bh2000PreviewCooldown = 0;
    Bh2000PreviewFlash = 0;
    Bh2000PreviewShots = 0;
    gamestatus = 3;
    Running = true;
    Paused = false;

    std::vector<uint8_t> bytes;
    const std::string name = LevelFileName(level);
    if (!bh2::fs::ReadAllBytes("beachhead/" + name, bytes)) {
        LoadDiagnostics.push_back("BH2000 preview: missing " + name);
        return;
    }
    bh2000::LevelFile levelFile;
    bh2000::LevelPlan plan;
    std::string error;
    if (!bh2000::ParseLevel(bytes, name, levelFile, error) ||
        !bh2000::BuildLevelPlan(levelFile, plan, error)) {
        LoadDiagnostics.push_back("BH2000 preview: " + name + ": " + error);
        return;
    }

    bullets = std::max(0, plan.ammo);
    rounds = std::max(0, plan.ammoShells);
    Bh2000PreviewTimeLeftMs = std::max(1, plan.time) * 1000;

    // Original BH2000 ReadLevel semantics (Beachhead16.exe 0x425F96/0x4261E3/
    // 0x42621F and the timer routine at 0x405D14):
    //   * Visible is the initial Object[].Visible value.
    //   * Delay alone does NOT hide a unit and does NOT set Visible=0.
    //   * A hidden object with Revive != 0 gets its Extra+8 countdown reduced
    //     by one per engine tick; at zero Revive is cleared and Visible=1.
    //   * Hidden/Revive=0 entries are reserve slots, not auto-spawned waves.
    // The old preview mistakenly treated every Delay as an automatic
    // millisecond spawn, dumping almost every vehicle in the first seconds.
    std::map<std::string, int> total;
    for (const auto& e : plan.entities) {
        if (!FindSpec(e.objectType)) continue;
        if (e.visible || e.revive) ++total[e.objectType];
    }

    std::map<std::string, int> seen;
    // Deterministic MSVCRT-style rand() (15-bit) used by Beachhead16.exe.
    // Original init: 0x404D5F..0x404EB4 for objects 11..22.
    uint32_t rngState = 1;
    auto nextRand = [&]() -> int {
        rngState = rngState * 1103515245u + 12345u;
        return static_cast<int>((rngState >> 16) & 0x7FFF);
    };
    std::array<float, 12> bargeX{};
    for (const auto& e : plan.entities) {
        const Bh2000PreviewSpec* sp = FindSpec(e.objectType);
        if (!sp) continue;
        const int k = seen[e.objectType]++;
        if (k >= sp->maxCount) continue;
        // Reserve slots (Visible=0, Revive=0) stay inactive in the preview.
        if (!(e.visible || e.revive)) continue;

        Bh2000PreviewUnit u;
        u.type = sp->type;
        u.slot = sp->baseSlot + k;
        u.group = e.objectGroup;
        u.delayTicks = std::max(0, e.delay);
        if (e.visible) {
            // Delay on an initially visible entry is ignored by BH2000.
            u.active = true;
            u.armed = false;
            u.spawned = true;
        } else {
            // Only hidden Revive!=0 entries are armed for countdown spawning.
            u.active = false;
            u.armed = true;
            u.spawned = false;
        }
        u.hp = sp->hp;
        u.y = sp->baseY;
        u.centerY = sp->centerY;
        u.halfW = sp->halfW;
        u.halfH = sp->halfH;
        u.speed = sp->speed;
        u.escapeAir = sp->air;

        if (u.type == 0) {
            // Exact BH2000 Barge spawn initialization constants (float at
            // 0x4400E8/Ec/F0/F4 and 0x404D5F..0x404EB4).
            u.yawDeg = 180.0f;
            u.z = static_cast<float>(nextRand() >> 3) - 89128.96f;
            u.extraA0 = static_cast<float>(nextRand() >> 5) - 1.41f;
            u.speed = 30.0f;
            u.mode = 1;
            float candidate = 0.0f;
            for (int tries = 0; tries < 1000; ++tries) {
                candidate = static_cast<float>(nextRand() >> 1) - 30.0f;
                bool ok = true;
                for (int j = 0; j < 12; ++j) {
                    if (j == k) continue;
                    if (std::fabs(bargeX[j] - candidate) < 2240.0f) {
                        ok = false;
                        break;
                    }
                }
                if (ok) break;
            }
            bargeX[k] = candidate;
            u.x = candidate;
        } else {
            const int n = std::min(6, std::max(1, total[e.objectType]));
            const int lane = k % n;
            const int row = k / n;
            u.x = (static_cast<float>(lane) - 0.5f * static_cast<float>(n - 1)) * sp->laneSpacing;
            u.z = (sp->air ? -8000.0f : -6000.0f) - static_cast<float>(row) * 800.0f;
            if (u.type == 1) {
                // Original 0x404FF3..0x405036 Tank init: TranslateY=40,
                // RotateY=180, extra pitch/height field=20.
                u.y = 40.0f;
                u.centerY = 110.0f;
                u.yawDeg = 180.0f;
                u.extraA0 = 20.0f;
            }
        }
        Bh2000PreviewMaxDelayTicks = std::max(Bh2000PreviewMaxDelayTicks, u.delayTicks);
        Bh2000PreviewUnits.push_back(u);
        ++Bh2000PreviewTotal;
    }
}

void Bh2Engine::ResetBh2000PreviewGame() {
    InitBh2000PreviewGame();
}

void Bh2Engine::UpdateBh2000PreviewGame() {
    if (Bh2000PreviewUnits.empty()) return;
    const int tickMs = 29; // engine Frame is consumed at fixed 0.029s steps
    Bh2000PreviewElapsedTicks += 1;
    Bh2000PreviewTimeLeftMs = std::max(0, Bh2000PreviewTimeLeftMs - tickMs);

    for (auto& u : Bh2000PreviewUnits) {
        if (u.armed && !u.active && !u.destroyed && !u.escaped) {
            // Beachhead16.exe 0x405D14..: pre-decrement per tick, then when
            // the countdown reaches <=0 reveal the object and clear Revive.
            --u.delayTicks;
            if (u.delayTicks > 0) continue;
            u.armed = false;
            u.spawned = true;
            u.active = true;
        }
        if (!u.active) continue;
        if (u.type == 0) {
            // Original Barge state machine, Beachhead16.exe 0x406805..:
            // Mode 1 advances 30/tick until TranslateZ passes Extra+0xA0;
            // Mode 2 decelerates by 1.25/tick; Mode 3 animates the ramp and
            // goes to Mode 4. Exact constants 0x4400FC=1.25, 0x4400DC=-1.525.
            if (u.mode == 1) {
                if (u.z <= u.extraA0) u.z += u.speed;
                else u.mode = 2;
            } else if (u.mode == 2) {
                u.speed -= 1.25f;
                if (u.speed <= 0.0f) {
                    u.mode = 3;
                    u.extraA0 = 2.0f;
                } else {
                    u.z += u.speed;
                }
            } else if (u.mode == 3) {
                u.rampAngle -= u.extraA0;
                u.extraA0 += -1.525f;
                if (u.rampAngle < 0.0f) {
                    u.rampAngle = -80.0f;
                    u.mode = 4;
                }
            }
            continue; // Barge movement is entirely original-state driven now
        }
        u.z += u.speed * static_cast<float>(tickMs) * 0.001f;
        const float escapeZ = u.escapeAir ? -900.0f : -5000.0f;
        if (u.z > escapeZ) {
            u.active = false;
            u.escaped = true;
            ++Bh2000PreviewEscaped;
        }
    }

    if (Bh2000PreviewTotal > 0 && Bh2000PreviewKills >= Bh2000PreviewTotal) {
        Bh2000PreviewVictory = true;
        gamestatus = 1;
        Running = false;
    } else if (Bh2000PreviewKills + Bh2000PreviewEscaped >= Bh2000PreviewTotal) {
        Bh2000PreviewVictory = (Bh2000PreviewKills >= Bh2000PreviewTotal);
        gamestatus = 0;
        Running = false;
    } else if (Bh2000PreviewTimeLeftMs <= 0 || (bullets <= 0 && rounds <= 0)) {
        Bh2000PreviewVictory = false;
        gamestatus = 0;
        Running = false;
    }
    Running = (gamestatus == 3);
}

void Bh2Engine::ApplyBh2000PreviewUnits() {
    for (const auto& u : Bh2000PreviewUnits) {
        if (u.slot < 0 || u.slot >= static_cast<int>(Bh2000PreviewObjects.size())) continue;
        Object[u.slot] = Bh2000PreviewObjects[u.slot];
        if (!u.active || u.destroyed || u.escaped) {
            Object[u.slot].Visible = 0;
            continue;
        }
        Object[u.slot].RotateY = u.yawDeg;
        resetobjectmatrix(u.slot);
        if (u.yawDeg != 0.0f) rotatey(u.slot);
        Object[u.slot].Mat10 = u.x;
        Object[u.slot].Mat11 = u.y;
        Object[u.slot].Mat12 = u.z;
        Object[u.slot].TranslateX = u.x;
        Object[u.slot].TranslateY = u.y;
        Object[u.slot].TranslateZ = u.z;
        Object[u.slot].Visible = 1;
        auto localRotate = [&](int part) {
            const ObjectInfo& seed = Bh2000PreviewObjects[part];
            const float elapsed = static_cast<float>(Bh2000PreviewElapsedTicks);
            Object[part].RotateX = seed.RotateX + seed.RotateXInc * elapsed;
            Object[part].RotateY = seed.RotateY + seed.RotateYInc * elapsed;
            Object[part].RotateZ = seed.RotateZ + seed.RotateZInc * elapsed;
            if (Object[part].RotateX != 0.0f) rotatex(part);
            if (Object[part].RotateY != 0.0f) rotatey(part);
            if (Object[part].RotateZ != 0.0f) rotatez(part);
        };

        if (u.type == 0) {
            // Original 0x405D14 Barge spawn block: revealing Barge num also
            // reveals its BargeRamp at num+12 (23..34). Those records carry
            // Link <barge> and local Translate (0,32,-430) / (0,44.8,-602).
            const int rampSlot = u.slot + 12;
            if (rampSlot >= 0 && rampSlot < static_cast<int>(Bh2000PreviewObjects.size())) {
                Object[rampSlot] = Bh2000PreviewObjects[rampSlot];
                Object[rampSlot].RotateX = u.rampAngle;
                resetobjectmatrix(rampSlot);
                rotatex(rampSlot);
                concatmatrix(u.slot, rampSlot);
                Object[rampSlot].Visible = 1;
            }
        } else if (u.type == 1) {
            // Original Tank init reveals turret num+6 (43..48), mount num+12
            // (49..54), gun num+18 (55..60) for every visible tank. Their
            // geometry uses Link to form 37→43→49→55; compose those local
            // transforms under the body matrix for the preview.
            int parent = u.slot;
            for (int delta : {6, 12, 18}) {
                const int part = u.slot + delta;
                if (part < 0 || part >= static_cast<int>(Bh2000PreviewObjects.size())) continue;
                Object[part] = Bh2000PreviewObjects[part];
                resetobjectmatrix(part);
                localRotate(part);
                concatmatrix(parent, part);
                Object[part].Visible = 1;
                parent = part;
            }
        } else if (u.type == 2) {
            // Original APC init reveals num+6 (67..72 ramp group); geometry
            // links ramp67..69 directly to APC61..63 (local 0,29,124).
            const int part = u.slot + 6;
            if (part >= 0 && part < static_cast<int>(Bh2000PreviewObjects.size())) {
                Object[part] = Bh2000PreviewObjects[part];
                resetobjectmatrix(part);
                localRotate(part);
                concatmatrix(u.slot, part);
                Object[part].Visible = 1;
            }
        } else if (u.type == 5) {
            // Original Heli1 spawn sets num+6 (Rotor94..99) and num+12
            // (Prop100..105) visible. Geometry links both directly to the
            // body slot88..93; their RotateInc is animated by the original
            // manager still pending, so they are static-attached here.
            for (int delta : {6, 12}) {
                const int part = u.slot + delta;
                if (part < 0 || part >= static_cast<int>(Bh2000PreviewObjects.size())) continue;
                Object[part] = Bh2000PreviewObjects[part];
                resetobjectmatrix(part);
                localRotate(part);
                concatmatrix(u.slot, part);
                Object[part].Visible = 1;
            }
        } else if (u.type == 6) {
            // Original Heli2 spawn: num+3 Ramp109..111, num+6 Rotor112..114,
            // num+9 Prop115..117, all linked to body106..108.
            for (int delta : {3, 6, 9}) {
                const int part = u.slot + delta;
                if (part < 0 || part >= static_cast<int>(Bh2000PreviewObjects.size())) continue;
                Object[part] = Bh2000PreviewObjects[part];
                resetobjectmatrix(part);
                localRotate(part);
                concatmatrix(u.slot, part);
                Object[part].Visible = 1;
            }
        } else if (u.type == 7) {
            // C130 original companion props num+1..num+4 (208..211), each
            // Link to the body207 with its own local translate/rotation.
            for (int delta = 1; delta <= 4; ++delta) {
                const int part = u.slot + delta;
                if (part < 0 || part >= static_cast<int>(Bh2000PreviewObjects.size())) continue;
                Object[part] = Bh2000PreviewObjects[part];
                resetobjectmatrix(part);
                localRotate(part);
                concatmatrix(u.slot, part);
                Object[part].Visible = 1;
            }
        }
    }
}

void Bh2Engine::ResolveBh2000PreviewShot() {
    if (Bh2000PreviewUnits.empty()) return;
    const float yr = cameray * (3.14159265f / 180.0f);
    const float xr = camerax * (3.14159265f / 180.0f);
    // Engine camera: yaw 0 looks along -Z; positive cameray turns left;
    // negative camerax looks down. Matches setviewmatrix()/BoundTest().
    const float fx = -std::sin(yr) * std::cos(xr);
    const float fy = std::sin(xr);
    const float fz = -std::cos(yr) * std::cos(xr);
    if (fz > -0.001f) return;
    const float eyeY = 820.0f;

    Bh2000PreviewUnit* best = nullptr;
    float bestT = 1e30f;
    for (auto& u : Bh2000PreviewUnits) {
        if (!u.active) continue;
        const float t = u.z / fz;
        if (t <= 0.0f) continue;
        const float rx = fx * t;
        const float ry = eyeY + fy * t;
        if (std::fabs(rx - u.x) < u.halfW && std::fabs(ry - u.centerY) < u.halfH) {
            if (t < bestT) {
                bestT = t;
                best = &u;
            }
        }
    }
    if (!best) return;
    const int damage = (Bh2000PreviewWeapon == 0) ? 1 : 3;
    best->hp -= damage;
    if (best->hp <= 0) {
        best->hp = 0;
        best->active = false;
        best->destroyed = true;
        ++Bh2000PreviewKills;
        Bh2000PreviewScore += 100;
    }
}

} // namespace bh2::core
