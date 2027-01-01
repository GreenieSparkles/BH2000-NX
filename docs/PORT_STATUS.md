# Port status — Level_00 technical preview

Checkpoint: 2027-01-02 (source snapshot matches the 2026-12-26 38BA test build)

## Overall

**This is still a preview, not a complete BH2000 port.** The current entry point uses the BH2002-NX-derived `Bh2Engine` framework, a BH2000-specific data reader, and a work-in-progress gameplay layer in `src/core/bh2_engine_bh2000_play.cpp`. The data and display layers are substantially ahead of the gameplay logic.

## What works now

### Data and rendering

- Boots to the existing BH2000 menu pages and can enter the new `Bh2Engine` `Level_00` preview from the main menu with `A`; `X` keeps the older legacy slice for comparison.
- BH2000 `Beachhead.3D` line-based reader:
  - 13 polytypes actually present in the file
  - 4/5/6/8-field vertex layouts and UV normalisation
  - persistent `Texture N` state, aliases, all 46 textures decoded into `Bh2Surface`
  - sky, ocean/terrain, bunker, gun mount and linked MG/cannon models render
- All BH2000 object-group bases used by the reader came from `Beachhead16.exe` `ReadGroup`; all 61 level scripts parse.
- Lightweight fixed-timestep preview path uses the engine's `RenderList`; HUD, crosshair and muzzle flash are drawn above it.
- BH2000 far geometry is renderable: `BoundTest` depth limit 120000 for BH2000 and GLES far plane 200000 (BH2000 Barge spawn Z reaches about -89129).

### Level_00 visible/revive state

The original `Visible`/`Revive`/`Delay` semantics were recovered from the exe and are implemented:

- `Visible` is the initial visibility; `Delay` on its own does not hide a unit and is not milliseconds.
- Only `Visible=0 && Revive!=0` entries count down per engine tick; at zero they become visible and `Revive` is cleared.
- Initial visible: **23** — Barge 11..22, Tank 37..39, APC 61..63, Jet 79/80, Helicopter1 92/93, C130 207.
- Hidden `Revive=1` delayed: **10** — Helicopter1 88..90 at tick 300, Jet 76..78 at tick 600, Bomber 73..74 at tick 800, Helicopter2 106..107 at tick 1000.
- Hidden `Revive=0` reserve slots are not auto-spawned by this path. Participating total is **33**.

### Models, hierarchy and animation

- Barge initialization and the first state-machine slice are migrated from the original executable:
  - random Z = `(rand>>3)-89128.96`, X = `(rand>>1)-30` with >=2240 separation
  - `RotateY=180`, speed 30/tick, target `Extra+0xA0`
  - Mode 1 advance, Mode 2 brake at 1.25/tick, Mode 3 ramp angle step -1.525 → Mode 4
- BargeRamp 23..34 restore when their Barge is visible, using original parent links and local offsets.
- Original companion visibility restored for:
  - Tank 37..39 → Turret 43..45 → TMount 49..51 → TGun 55..57
  - APC 61..63 → Ramp 67..69
  - Helicopter1 → own +6 Rotor and +12 Prop
  - Helicopter2 → +3 Ramp, +6 Rotor, +9 Prop
  - C130 207 → four Props 208..211
- Original geometry `RotateX/Y/ZInc` now advances once per tick, so rotors and propellers animate.

### Preview gameplay and audio

- Right Stick aims; `ZR`/`A` fires; `Y` switches machine gun / cannon; `B` returns to menu; `+` exits.
- Preview HUD: weapon, MG/cannon ammo, score, targets, countdown, mission-complete/failed overlay.
- Preview shot logic uses a ray against simple unit boxes with custom HP/damage/score, then drives victory/failure. **These are preview rules, not migrated BH2000 weapons logic.**
- Audio through the reused BH2002-NX `SwitchAudio` mixer:
  - looping `beachhead/Beach.xm` music
  - `beachhead/Rifle.wav`, `CanonClose.wav`, `ExBig.wav`, `ExHit.wav`, `Prize.wav`
  - game-page events call the mixer for MG/cannon shots, kills, hits and prize/mission sound
- **Project owner reported on 2027-01-02 that music and sound effects are now audible on Switch hardware.** This verifies basic audio output only; it is not the original BH2000 `SoundManager` slot implementation.

## Native regression evidence

Latest run of `tools/bh2_engine_bh2000_render_regression.exe` on the 2026-12-26 working tree:

```
static preview: draws=107 sorted=12 objects=0..10,11..34,37..39,43..45,49..51,55..57,
               61..63,67..69,79,80,92,93,207..211
engine preview includes ... total=33 initial=23 delayed=10
preview delays: ticks=1000 total=33 spawned=33 pendingArmed=0 escaped=0 kills=1 score=100
                running=1 bargeDz=29970.0 bargeMode=1
preview late draw objects (67)
preview kill-all: kills=33/33 score=3300
preview victory: victory=1 running=0 gamestatus=1
PASS
```

The regression also asserts Heli1 Rotor98.RotateY and C130 Prop208.RotateZ are non-static at tick 1000. This proves the listed preview behaviours; it is not full original-game parity.

## Hardware verification state

- Earlier preview builds were run on Switch by the project owner; initial units were visible.
- The project owner reports that the current preview's music and sound effects are audible (2027-01-02).
- No automated Switch emulator test is used. Native regression plus WSL devkitA64 Switch build are the automated gates.

## Known limitations / not done

- Tank, APC, Jet, Bomber, Helicopter1/2 and C130 **still use approximate preview movement/AI**. Only Barge's init/state slice is original-derived.
- Original `VehicleManager` is a single ~63KB function with 15 jump tables; only Barge is done. Tank has 13 states, APC 10, etc.
- Original `WeaponsManager`, projectile/tracer objects, turret/camera control, damage/HP, score and win conditions are not migrated. Current hit/damage/score logic is invented for the preview.
- Original `SoundManager` (recovered 61 slots / 33 WAVs) is not wired. Audio currently uses the Switch mixer directly for one XM and five WAVs.
- No troop unloading, infantry, smoke/explosion sprites, supply drops, original UI flow, or complete state transitions.
- Only `Level_00` has a preview path; the other 60 level scripts parse but are not playable through original logic. 61/61 parsing is not 61/61 gameplay.
- The current menu is the earlier BH2000-using slice/portal, not a full original menu/settings/save system.
- No complete original HUD or camera parity.
- Source is not yet a clean drop-in of original logic; treat `bh2_engine_bh2000_play.cpp` as temporary transitional code to be replaced.

## Source map

- `src/core/bh2_engine_bh2000.cpp` — BH2000 line-based geometry/texture reader.
- `src/core/bh2_engine_bh2000_play.cpp` — Level_00 preview state and WIP original Barge slice.
- `src/core/bh2_engine.cpp/.hpp` — reused BH2002-NX engine framework plus BH2000 detection/BoundTest changes.
- `src/core/bh2_level.cpp` — original BH2000 object table / ReadGroup bases.
- `src/bh2000/bh2000_level.cpp` — 61-level text parser.
- `src/render/gles_renderer.cpp` — shared GLES renderer, far plane, BH2000 HUD texture handling.
- `src/main_bh2000_poc.cpp` — menu/input/HUD/audio glue.
- `third_party/BeachLattice/` — vendored asset parsers.
- `tools/bh2_engine_bh2000_render_regression.cpp` — native regression described above.
- `docs/REVERSE_ENGINEERING.md` — exe evidence, object slots, Visible/Revive/Delay and Barge state facts.

## Immediate next work

1. Continue migrating the original `VehicleManager` per unit (Tank/APC/air groups), replacing preview movement/AI.
2. Migrate original `WeaponsManager`, projectile/hit/HP/score and win/failure logic.
3. Wire original 61-slot SoundManager table to BH2000 WAVs instead of the preview direct playback.
4. Validate Level_00 end-to-end with original state transitions, then the remaining 60 levels.
