# Port status — first playable 3D slice

Checkpoint: 2026-12-26

## What works now

- Native Switch NRO using the BH2002-NX EGL/GLES2/libnx platform layer.
- Boots directly into a first-person 3D BH2000 scene (`page == 5`).
- Geometry built from the original `Beachhead.3D`:
  - Sky (texture 0, 1, 2, 472)
  - NewTerrain (texture 3, 471)
  - MyBunker (texture 476)
  - Barge1A target (texture 14)
- 7 static batches + 1 Barge batch:
  - 24,150 static vertices
  - 447 Barge vertices
- 8 real TMAP8/RGB textures and their CLUTs decoded with BeachLattice `TexParser`.
- Right Stick aim; ZR or A fires; B toggles the 3D scene / menu; Plus exits.
- Hit scan against the Barge box; hit/miss crosshair feedback; score increments by 100.
- `Level_00` parsing provides:
  - Ammo = 250
  - Time = 120
  - Aggression[0] = 6
  - Barge group count = 12
- HUD (using BH2002-NX font atlas):
  - Level / score
  - Barges left / total
  - Ammo
  - Time
  - controls hint
  - time-up / out-of-ammo restart prompt (A restarts the slice)
- SPR/PAL main menu remains available with B.

## Hardware verification state

- The earlier 3D slice (same scene, single Barge, no Level_00 HUD) was confirmed working on Nintendo Switch hardware by the project owner.
- The latest build with Level_00 HUD, ammo/time, font atlas and restart logic compiles successfully; it is pending hardware verification.

## Known limitations

- **One Barge at a time.** The 12 Barge count comes from Level_00 but targets are not spawned according to `Visible`/`Delay`/`Revive` or group state.
- Only 4 model blocks are used: Sky, NewTerrain, MyBunker, Barge1A.
- No Tank / APC / Bomber / Jet / Helicopter / C130; no damage, AI, projectiles, muzzle effects or gun model.
- Hit test is a simple ray/plane bounding-box check; no per-polygon collision.
- Camera is fixed at (0, 800, 0), FOV 60°, no turret recoil or movement.
- No audio/XM playback in the port yet; no save or settings integration.
- Rendering is unlit; terrain has no sorting/occlusion optimization; no view-frustum culling.
- HUD font comes from BH2002-NX assets, not an extracted BH2000 bitmap font.
- `.tmap32`, `.hmap`, animated textures and most `.rmap8`/clut variants remain unintegrated.
- Key-function comparison is only an initial anchor pass; no Ghidra-level CFG match.

## Immediate next work

1. Hardware-test the Level_00 HUD build; adjust HUD/font layout.
2. Turn the Level_00 object groups into a real wave schedule and instantiate multiple Barges; use `Visible`, `Delay`, `Revive`.
3. Add other unit models and textures (M48, M113, F4, B52, Cobra, CH53, C130).
4. Add hit points, projectile/tracer visuals, damage, explosions, score rules.
5. Wire audio (BH2000 WAV list, XM music) and input/settings.
6. Performance pass and full 61-level compatibility test.

## Source map

- `src/bh2000/bh2000_level.cpp` — line-based Level_xx parser. Handles missing `Visible` value in Level_14 as 0.
- `src/bh2000/bh2000_world.cpp` — parses `.3D`, selects scene blocks, applies part transforms, fan triangulates, normalizes UVs.
- `src/main_bh2000_poc.cpp` — current game loop, Level_00 values, HUD, Barge state, input and menu.
- `src/render/gles_renderer.cpp` — `DrawWorldTriangles` addition.
- `third_party/BeachLattice/src/` — vendored parsers with local fixes documented in `THIRD_PARTY_NOTICES.md`.
