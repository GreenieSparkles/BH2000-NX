// Regression test for the BH2000 -> Bh2Engine geometry/render bridge.
// Build with tools/build_native_tests_msvc.cmd and run with the BH2000 data root.
#include "core/bh2_engine.hpp"
#include "core/bh2_level.hpp"
#include "platform/fs.hpp"

#include <cstdio>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

using bh2::core::Bh2Engine;

static int Fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <BH2000_PC_data_root>\n", argv[0]);
        return 2;
    }
    bh2::fs::Init(argv[1]);
    bh2::core::Bh2StartSettings settings = bh2::core::Bh2StartSettings::Default(1);
    settings.Level = 0; // BH2000's first mission is Level_00 (0-based).
    settings.Sound = false;
    auto engine = std::make_unique<Bh2Engine>(settings, 1);

    std::printf("flags: Bh2000Assets=%d polycount=%d cameray=%.1f draws=%zu\n",
                engine->Bh2000Assets ? 1 : 0, engine->polycount, engine->cameray,
                engine->RenderList.Draws.size());
    if (!engine->Bh2000Assets) return Fail("Bh2000Assets flag was not set");
    if (engine->level != 0) return Fail("BH2000 engine did not start at Level_00");
    if (engine->polycount != 8600) {
        std::fprintf(stderr, "FAIL: polygon count is %d, expected 8600\n", engine->polycount);
        return 1;
    }
    if (engine->Object[37].DataPtr <= 0) return Fail("object 37 has no geometry stream");

    // The group bases are directly recovered from Beachhead16.exe ReadGroup
    // (0x425E3A..0x425F6E). Verify our level adapter uses those values, not
    // the temporary BH2002 ranges.
    {
        std::vector<uint8_t> levelBytes;
        if (!bh2::fs::ReadAllBytes("beachhead/Level_00", levelBytes)) {
            return Fail("cannot read beachhead/Level_00 for group-base check");
        }
        std::vector<bh2::core::LevelCommand> cmds;
        std::string err;
        if (!bh2::core::ParseLevelFile("Level_00", levelBytes, cmds, err)) {
            std::fprintf(stderr, "FAIL: Level_00 parser: %s\n", err.c_str());
            return 1;
        }
        std::vector<int> bases;
        for (const auto& c : cmds) if (c.name == "Object") bases.push_back(c.args[0]);
        const std::vector<int> expected = {11, 37, 61, 73, 76, 88, 106, 207};
        if (bases != expected) {
            return Fail("BH2000 object-group bases do not match Beachhead16.exe");
        }
        std::printf("Level_00 group bases:");
        for (int b : bases) std::printf(" %d", b);
        std::printf("\n");
    }

    // Inspect the raw converted stream for the first M48 tank.  Before this
    // fix every converted polygon carried a BoundingVol opcode.
    int p = engine->Object[37].DataPtr;
    std::map<int, int> opcounts;
    int guard = 0;
    while (p > 0 && p < engine->DatabaseEnd && guard++ < 1000000) {
        int w = engine->mem[p].i;
        int op = (w >> 24) & 0xFF;
        int len = (w >> 8) & 0xFF;
        if (w == 1 || w == 0) break;
        // State instructions carry their size in the opcode, not in the
        // general (word >> 8) length byte used by polygon records.
        if (op == 0x08) { p += 3; continue; } // texture state
        if (op == 0x04 || op == 0x0C) { p += 2; continue; } // color / render state
        if (op == 0x14 || op == 0x20 || op == 0x24 || op == 0x28 || op == 0x2C) {
            ++opcounts[op];
        }
        if (op == 0x10 && len == 0) break;
        if (len == 0) break;
        p += len;
    }
    std::printf("object 37 polygon opcodes:");
    for (const auto& kv : opcounts) std::printf(" 0x%02X=%d", kv.first, kv.second);
    std::printf("\n");
    if (opcounts[0x24] <= 0) return Fail("object 37 has no TexturedL (TRHLight16Z) polygons");
    if (opcounts[0x14] <= 0) return Fail("object 37 has no Smooth (SmoothZ) polygons");

    const int surfCount = static_cast<int>(engine->Surfaces.size());
    std::printf("decoded surfaces=%d, texture slot 15 surface=%d\n", surfCount,
                engine->Texture[15].txtrsurf);
    if (surfCount < 20) return Fail("too few BH2000 textures decoded");
    auto* tankSurface = engine->GetSurface(engine->Texture[15].txtrsurf);
    if (!tankSurface || tankSurface->Width != 512 || tankSurface->Height != 512) {
        return Fail("M48 RGB texture was not decoded to the expected 512x512 surface");
    }

    bh2::core::Bh2FrameInput input;
    // Direct aim keeps the desktop pointer out of the test; the title starts
    // with zero deltas, matching a freshly started game.
    engine->ApplyPortSettings(0, 0, 0, true);
    // The old playable slice looked 0.11 rad downward from y=800. Use the
    // equivalent BH2000 engine pitch so the beach/units enter the frustum.
    engine->camerax = -6.3f;
    engine->cameray = 0.0f;
    engine->Frame(input);

    std::printf("after Frame: draws=%zu sorted=%zu aborted=%d rejected=%d clipped=%d lights=%zu\n",
                engine->RenderList.Draws.size(), engine->RenderList.Sorted.size(),
                engine->RenderList.Aborted ? 1 : 0, engine->RenderList.RejectedObjects,
                engine->RenderList.ClippedSortPolys, engine->RenderList.Lights.size());
    if (engine->RenderList.Aborted) return Fail("render list was aborted");
    if (engine->RenderList.Draws.empty()) return Fail("BH2000 frame produced zero draws");
    if (engine->RenderList.Sorted.empty()) return Fail("BH2000 frame produced zero sorted polygons");
    if (!engine->Bh2000Assets) return Fail("BH2000 flag lost after Frame");

    std::set<int> drawnObjects;
    std::map<int, int> classCounts;
    for (const auto& d : engine->RenderList.Draws) {
        drawnObjects.insert(d.Object);
        ++classCounts[static_cast<int>(d.Class)];
    }
    std::printf("draw objects=%zu, smooth-class draws=%d, textured-class draws=%d, "
                "texturedL-class draws=%d\n",
                drawnObjects.size(), classCounts[0], classCounts[2], classCounts[3]);
    std::printf("drawn objects:");
    for (int o : drawnObjects) std::printf(" %d", o);
    std::printf("\n");
    if (drawnObjects.empty()) return Fail("no objects in draw list");
    if (classCounts[3] <= 0) return Fail("no lit-texture (TexturedL) draws emitted");

    // Exercise the partially migrated gameplay managers for a few seconds
    // with aiming and firing, so out-of-range object logic cannot regress
    // silently behind a clean single-frame Draws test.
    int stressFrames = 0;
    bh2::core::Bh2FrameInput stress{};
    stress.CursorX = 320;
    stress.CursorY = 240;
    for (int i = 0; i < 600; ++i) {
        stress.AimDeltaX = (i % 120 < 30) ? 0.35f : 0.0f;
        stress.AimDeltaY = (i % 180 < 20) ? 0.05f : 0.0f;
        stress.ButtonEvent = bh2::core::Bh2ButtonEvent::None;
        stress.Key = 0;
        if (i == 20) stress.ButtonEvent = bh2::core::Bh2ButtonEvent::Down;
        if (i == 180) stress.ButtonEvent = bh2::core::Bh2ButtonEvent::Up;
        if (i == 300) stress.Key = ' ';
        engine->Frame(stress);
        ++stressFrames;
        if (!engine->Running) break;
    }
    std::printf("stress: frames=%d running=%d game=%d level=%d draws=%zu sorted=%zu aborted=%d\n",
                stressFrames, engine->Running ? 1 : 0, engine->gamestatus, engine->level,
                engine->RenderList.Draws.size(), engine->RenderList.Sorted.size(),
                engine->RenderList.Aborted ? 1 : 0);
    if (engine->RenderList.Aborted) return Fail("render list aborted during multi-frame stress");

    // The Switch package runs this transitional static-scene preview mode
    // (camera only) until the BH2000 managers replace the BH2002 ranges.
    auto preview = std::make_unique<Bh2Engine>(settings, 1);
    preview->Bh2000StaticPreview = true;
    preview->ApplyPortSettings(0, 0, 0, true);
    preview->camerax = -6.3f;
    preview->cameray = 0.0f;
    bh2::core::Bh2FrameInput pin{};
    pin.CursorX = 320;
    pin.CursorY = 240;
    preview->Frame(pin);
    std::set<int> previewObjs;
    for (const auto& d : preview->RenderList.Draws) previewObjs.insert(d.Object);
    std::printf("static preview: draws=%zu sorted=%zu aborted=%d objects=",
                preview->RenderList.Draws.size(), preview->RenderList.Sorted.size(),
                preview->RenderList.Aborted ? 1 : 0);
    for (int o : previewObjs) std::printf(" %d", o);
    std::printf("\n");
    for (const auto& d : preview->RenderList.Draws) {
        std::printf("  preview draw obj=%d polys=%d class=%d mode=%d surface=%d color=%06X\n",
                    d.Object, d.Polys, static_cast<int>(d.Class), d.State.Mode,
                    d.State.Surface, d.State.Color & 0xFFFFFF);
    }
    if (preview->RenderList.Aborted) return Fail("static preview render aborted");
    if (preview->RenderList.Draws.empty()) return Fail("static preview produced no draws");
    for (int o : previewObjs) {
        if (o < 0 || o > 211) return Fail("preview drew an out-of-range object");
    }
    const bool hasSky = previewObjs.count(0) != 0;
    const bool hasTerrain = previewObjs.count(1) != 0;
    const bool hasMg = previewObjs.count(8) != 0 && previewObjs.count(9) != 0 &&
                       previewObjs.count(10) != 0;
    // Authored Level_00 initial state per Beachhead16.exe ReadLevel/Frame timer:
    // 12 Barges + 3 Tanks + 3 APCs + 2 Jets(79/80) + 2 Heli1(92/93) + C130 = 23.
    const bool hasBarge = previewObjs.count(11) && previewObjs.count(22);
    const bool hasTank = previewObjs.count(37) && previewObjs.count(38) &&
                         previewObjs.count(39);
    const bool hasApc = previewObjs.count(61) && previewObjs.count(62) &&
                        previewObjs.count(63);
    const bool hasJet = previewObjs.count(79) && previewObjs.count(80);
    const bool hasHeli = previewObjs.count(92) && previewObjs.count(93);
    const bool hasC130 = previewObjs.count(207) != 0;
    int initialActive = 0, delayedPending = 0;
    for (const auto& u : preview->Bh2000PreviewUnits) {
        if (u.destroyed || u.escaped) continue;
        if (u.active) ++initialActive;
        if (u.armed && !u.active) ++delayedPending;
    }
    std::printf("engine preview includes sky=%d terrain=%d mg_mount(8/9/10)=%d "
                "barge=%d tank=%d apc=%d jet=%d heli=%d c130=%d total=%d "
                "initial=%d delayed=%d\n",
                hasSky ? 1 : 0, hasTerrain ? 1 : 0, hasMg ? 1 : 0,
                hasBarge ? 1 : 0, hasTank ? 1 : 0, hasApc ? 1 : 0, hasJet ? 1 : 0,
                hasHeli ? 1 : 0, hasC130 ? 1 : 0, preview->Bh2000PreviewTotal,
                initialActive, delayedPending);
    if (!hasSky) return Fail("static preview did not emit sky object 0");
    if (!hasTerrain) return Fail("static preview did not emit terrain object 1");
    if (!hasMg) return Fail("preview did not emit BH2000 machine-gun mount 8/9/10");
    if (!hasBarge || !hasTank || !hasApc || !hasJet || !hasHeli || !hasC130) {
        return Fail("preview did not emit the 23 origin-authored visible Level_00 units");
    }
    if (preview->Bh2000PreviewTotal != 33) {
        std::fprintf(stderr, "FAIL: preview Level_00 participating total=%d, expected 33\n",
                     preview->Bh2000PreviewTotal);
        return 1;
    }
    if (initialActive != 23 || delayedPending != 10) {
        return Fail("Level_00 initial visible/active count or Revive-delayed count is not 23/10");
    }
    const float bargeZ0 = preview->Bh2000PreviewUnits[0].z;

    // Machine-gun fire consumes BH2000 ammo and reports a shot event.
    const int bulletsBefore = preview->bullets;
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::Down;
    preview->Frame(pin);
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::None;
    if (preview->Bh2000PreviewShots != 1 || preview->bullets != bulletsBefore - 1) {
        return Fail("preview machine gun did not fire/consume bullets");
    }
    if (preview->Bh2000PreviewFlash <= 0) return Fail("preview machine gun produced no muzzle flash");
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::Up;
    preview->Frame(pin);
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::None;

    // Y/key ' ' switches to the separate BH2000 CanonMount142/Canon143 pair.
    pin.Key = ' ';
    preview->Frame(pin);
    pin.Key = 0;
    if (preview->Bh2000PreviewWeapon != 1) return Fail("preview weapon switch to cannon failed");
    std::set<int> cannonObjs;
    for (const auto& d : preview->RenderList.Draws) cannonObjs.insert(d.Object);
    if (!cannonObjs.count(143) || cannonObjs.count(8)) {
        std::printf("  cannon check: weapon=%d objs=", preview->Bh2000PreviewWeapon);
        for (int o : cannonObjs) std::printf(" %d", o);
        std::printf(" obj143 vis=%d dp=%d parent=%d\n",
                    preview->Object[143].Visible, preview->Object[143].DataPtr,
                    preview->Object[143].Parent);
        return Fail("preview did not switch to BH2000 Canon143");
    }
    const int roundsBefore = preview->rounds;
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::Down;
    preview->Frame(pin);
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::None;
    if (preview->Bh2000PreviewShots != 2 || preview->rounds != roundsBefore - 1) {
        return Fail("preview cannon did not fire/consume rounds");
    }
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::Up;
    preview->Frame(pin);
    std::printf("preview fire/switch: shots=%u bullets=%d rounds=%d cannonObj=143\n",
                preview->Bh2000PreviewShots, preview->bullets, preview->rounds);

    // Reproduce the original Delay semantics recovered from Beachhead16.exe:
    // Delay is a per-tick countdown on hidden Revive=1 entries only. Verify
    // that the authored groups release at 300/600/800/1000 ticks, not at once.
    pin.ButtonEvent = bh2::core::Bh2ButtonEvent::None;
    auto spawnedCount = [&]() {
        int c = 0;
        for (const auto& u : preview->Bh2000PreviewUnits) if (u.spawned) ++c;
        return c;
    };
    auto advanceTo = [&](int targetTick) {
        while (preview->Bh2000PreviewElapsedTicks < targetTick) preview->Frame(pin);
    };
    advanceTo(150);
    if (spawnedCount() != 23) return Fail("Delay spawned hidden units before tick 300");
    advanceTo(299);
    if (spawnedCount() != 23) return Fail("Delay spawned units before the 300-tick Heli1 wave");
    preview->Frame(pin); // tick 300: three Revive=1 Helicopter1 slots (88..90)
    if (spawnedCount() != 26) return Fail("Helicopter1 Delay=300 wave did not spawn on tick 300");
    advanceTo(599);
    if (spawnedCount() != 26) return Fail("Delay spawned units before the 600-tick Jet wave");
    preview->Frame(pin); // tick 600: three Revive=1 Jet slots (76..78)
    if (spawnedCount() != 29) return Fail("Jet Delay=600 wave did not spawn on tick 600");
    advanceTo(799);
    if (spawnedCount() != 29) return Fail("Delay spawned units before the 800-tick Bomber wave");
    preview->Frame(pin); // tick 800: two Revive=1 Bomber slots (73..74)
    if (spawnedCount() != 31) return Fail("Bomber Delay=800 wave did not spawn on tick 800");
    advanceTo(999);
    if (spawnedCount() != 31) return Fail("Delay spawned units before the 1000-tick Heli2 wave");
    preview->Frame(pin); // tick 1000: two Revive=1 Helicopter2 slots (106..107)
    if (spawnedCount() != 33) return Fail("Helicopter2 Delay=1000 wave did not spawn on tick 1000");
    int pending = 0;
    for (const auto& u : preview->Bh2000PreviewUnits)
        if (u.armed && !u.destroyed && !u.escaped) ++pending;
    const float bargeDz = preview->Bh2000PreviewUnits[0].z - bargeZ0;
    std::printf("preview delays: ticks=%d total=%d spawned=%d pendingArmed=%d escaped=%d kills=%d score=%d running=%d bargeDz=%.1f bargeMode=%d\n",
                preview->Bh2000PreviewElapsedTicks, preview->Bh2000PreviewTotal,
                spawnedCount(), pending, preview->Bh2000PreviewEscaped,
                preview->Bh2000PreviewKills, preview->Bh2000PreviewScore,
                preview->Running ? 1 : 0, bargeDz, preview->Bh2000PreviewUnits[0].mode);
    if (pending != 0) return Fail("some Revive-delayed units never spawned");
    if (!preview->Running) return Fail("preview level ended before tick 1000 unexpectedly");
    if (bargeDz < 29000.0f || bargeDz > 31000.0f) {
        return Fail("Barge did not advance by the original 30 units/tick for 999 ticks");
    }
    if (preview->Bh2000PreviewUnits[0].mode != 1) {
        return Fail("Barge state machine left Mode1 before reaching Extra+0xA0 target");
    }
    // Geometry RotateInc must actually animate companion models, not just be
    // copied as static transforms: Heli1 slot92 Rotor98 (YInc 55), C130 prop208 (ZInc -34).
    if (preview->Object[98].Visible != 1 || std::fabs(preview->Object[98].RotateY) < 1000.0f) {
        return Fail("Helicopter1 rotor RotateInc animation is not active at tick1000");
    }
    if (preview->Object[208].Visible != 1 || std::fabs(preview->Object[208].RotateZ) < 1000.0f) {
        return Fail("C130 propeller RotateInc animation is not active at tick1000");
    }
    std::set<int> lateObjs;
    for (const auto& d : preview->RenderList.Draws) lateObjs.insert(d.Object);
    std::printf("preview late draw objects (%zu):", lateObjs.size());
    for (int o : lateObjs) std::printf(" %d", o);
    std::printf("\n");
    if (preview->Bh2000PreviewKills < 1 || preview->Bh2000PreviewScore < 100) {
        return Fail("preview shots did not register a BH2000 unit hit/kill/score");
    }

    // Separate untouched run for the kill->victory transition: force all
    // Revive countdowns to zero (still through the normal Update loop) before
    // units move far, then aim the cannon at each active slot through the same
    // public ray/box/hp path used by Frame.
    auto victory = std::make_unique<Bh2Engine>(settings, 1);
    victory->Bh2000StaticPreview = true;
    victory->ApplyPortSettings(0, 0, 0, true);
    victory->camerax = -6.3f;
    victory->cameray = 0.0f;
    victory->Frame(pin); // initialize preview state
    for (auto& u : victory->Bh2000PreviewUnits) if (u.armed) u.delayTicks = 0;
    victory->Frame(pin); // countdown 0 spawns all remaining Revive units
    int victorySpawned = 0;
    for (const auto& u : victory->Bh2000PreviewUnits) if (u.spawned) ++victorySpawned;
    if (victorySpawned != victory->Bh2000PreviewTotal || victorySpawned != 33) {
        return Fail("victory setup did not spawn all 33 participating Level_00 units");
    }
    victory->Bh2000PreviewWeapon = 1;
    for (auto& u : victory->Bh2000PreviewUnits) {
        if (!u.active || u.destroyed) continue;
        const float dx = u.x, dz = u.z;
        victory->cameray = std::atan2(-dx, -dz) * 180.0f / 3.14159265f;
        const float dist = std::sqrt(dx * dx + dz * dz);
        float sy = dist > 1.0f ? (u.centerY - 820.0f) / dist : 0.0f;
        sy = std::max(-1.0f, std::min(1.0f, sy));
        victory->camerax = std::asin(sy) * 180.0f / 3.14159265f;
        int guard = 0;
        while (u.active && guard++ < 20) victory->ResolveBh2000PreviewShot();
    }
    std::printf("preview kill-all: kills=%d/%d score=%d\n",
                victory->Bh2000PreviewKills, victory->Bh2000PreviewTotal,
                victory->Bh2000PreviewScore);
    if (victory->Bh2000PreviewKills != victory->Bh2000PreviewTotal) {
        return Fail("preview kill-all did not destroy every BH2000 unit");
    }
    victory->Frame(pin); // neutral tick must trigger victory/game over
    std::printf("preview victory: victory=%d running=%d gamestatus=%d\n",
                victory->Bh2000PreviewVictory ? 1 : 0, victory->Running ? 1 : 0,
                victory->gamestatus);
    if (!victory->Bh2000PreviewVictory || victory->Running || victory->gamestatus != 1) {
        return Fail("preview victory transition did not complete");
    }

    std::printf("PASS: BH2000 geometry conversion feeds Bh2Engine Render()\n");
    return 0;
}
