# BH2000-NX

A work-in-progress, fan-made native Nintendo Switch port / reimplementation of **Beach Head 2000** (Digital Fusion, 2000), built with C++20, OpenGL ES 2.0 and libnx.

This is an independent research project. It is not affiliated with, endorsed by or sponsored by Digital Fusion, the original game's publishers, or the BH2002-NX project.

> **No copyrighted BH2000 game data is included in this repository.** You must own the original PC game and supply its data files yourself. See [docs/GAME_DATA.md](docs/GAME_DATA.md).

## Current status

**Technical preview, not the complete game.** The current working branch boots into a BH2000 `Level_00` scene built on the reconstructed `Bh2Engine` runtime, but only part of BH2000's gameplay logic has been recovered. It is not a complete 61-level port and must not be presented as one.

What is implemented in this snapshot:

- A BH2000-specific `Beachhead.3D` reader and `Bh2000` runtime detection; the 13 polytypes, 4/5/6/8-field vertex layouts and 46 textures used by the PC data are decoded into the BH2002-NX GLES renderer.
- All 61 BH2000 level files parse, with object-group bases recovered from `Beachhead16.exe`'s `ReadGroup`.
- `Level_00` initial state follows the original `Visible`/`Revive`/`Delay` rules: **23 initially visible targets + 10 `Revive=1` countdown targets = 33 participating targets**. The ten delayed slots appear at ticks 300 / 600 / 800 / 1000. Hidden `Revive=0` slots are not auto-spawned.
- Original Barge spawn initialization and movement state machine (random Z/X placement, speed 30/tick, braking at 1.25/tick, ramp-angle state). BargeRamp slots 23..34 are attached with the original parent link.
- Original companion slots for Tank turret/mount/gun (37→43→49→55), APC ramp, Helicopter1/Helicopter2 rotors/props, and C130's four propellers are restored. Geometry `RotateInc` drives rotor/propeller animation.
- Playable preview controls: right-stick aim, `ZR`/`A` fire, `Y` switch machine gun/cannon, HUD for weapon/ammo/score/targets/time, hit/miss feedback, score and a Level_00 victory/failure overlay.
- Audio through the reused BH2002-NX `SwitchAudio` mixer: looping `beachhead/Beach.xm` plus BH2000 WAVs (`Rifle.wav`, `CanonClose.wav`, `ExBig.wav`, `ExHit.wav`, `Prize.wav`). **The project owner has confirmed on Switch hardware that music and sound effects are audible.**

What is still missing or only a preview approximation:

- Tank, APC, Jet, Bomber, Helicopter1/2 and C130 still use an approximation for movement/AI/attack. Only the Barge state machine is migrated from the original executable.
- WeaponsManager, projectiles/tracers, the original camera/turret control, damage/HP/scoring rules and victory/failure logic are preview implementations.
- Original `SoundManager` slot mapping is not migrated. The preview directly plays five BH2000 WAVs and one XM file through `SwitchAudio`; it does not yet use the recovered 61-slot/33-WAV BH2000 table.
- Troop unloading, surviving unit states, the 61-level flow, original HUD/menus and full save/settings support are not complete.
- Only `Level_00` has a playable preview path.

See [docs/PORT_STATUS.md](docs/PORT_STATUS.md) for the detailed status and [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md) for the recovered BH2000 facts.

## Screenshots and demo video

Captures from the **current Level_00 preview build** (2027-01-02 test, `Bh2Engine` runtime with HUD, vehicles and audio):

![BH2000-NX Level_00 preview — aircraft and cannon](docs/media/screenshot-2027-01-02-01-preview.png)

![BH2000-NX Level_00 preview — helicopters](docs/media/screenshot-2027-01-02-02-helicopters.png)

![BH2000-NX Level_00 preview — guns](docs/media/screenshot-2027-01-02-03-guns.png)

![BH2000-NX Level_00 preview — cannon](docs/media/screenshot-2027-01-02-04-cannon.png)

[Watch the 2027-01-02 Level_00 preview video (mp4, ~19 MB, 30 s, 1280×720)](docs/media/bh2000-nx-level00-preview-2027-01-02.mp4)

Earlier 3D test demo (2026-12-26) — main menu and basic 3D scene from before the `Bh2Engine` preview:

![BH2000-NX — main menu (earlier demo)](docs/media/screenshot-01-menu.png)

![BH2000-NX — 3D gameplay (earlier demo)](docs/media/screenshot-03-gameplay.png)

[Watch the 2026-12-26 demo video](docs/media/bh2000-nx-3d-demo-2026-12-26.mp4)

## Controls

| Input | Action |
|---|---|
| A on main menu | Enter the `Bh2Engine` `Level_00` preview |
| X on main menu | Enter the older legacy slice for comparison |
| Right Stick | Aim the turret |
| ZR or A | Fire |
| Y | Switch machine gun / cannon |
| B | Return to the main menu |
| Plus | Exit |
| A after Level_00 ends | Restart the preview |

## Build

Requirements:

- WSL2 (or Linux) with devkitPro at `/opt/devkitpro`
- devkitA64, libnx, EGL / GLES2, switch-tools
- Bash

```bash
# from the repository root, in WSL:
bash tools/build_poc_wsl.sh
```

If devkitPro is installed elsewhere, change `DKP=/opt/devkitpro` at the top of the script.

Output: `release/BH2000-PoC.nro`. This is a Nintendo Switch homebrew NRO, not an NSP.

For the native regression build (Windows MSVC), see [docs/BUILDING.md](docs/BUILDING.md). `tools/bh2_engine_bh2000_render_regression.cpp` checks the Level_00 initial state, Revive tick schedule, Barge movement, companion visibility, RotateInc animation, firing/score and victory transition against a supplied BH2000 data root.

## Runtime data layout

Put the NRO and data under `sdmc:/switch/BH2000-PoC/`:

```
sdmc:/switch/BH2000-PoC/BH2000-PoC.nro
sdmc:/switch/BH2000-PoC/data/loc/font.tga
sdmc:/switch/BH2000-PoC/data/loc/glyphs.csv
sdmc:/switch/BH2000-PoC/data/Menus.spr
sdmc:/switch/BH2000-PoC/data/Menus.pal
sdmc:/switch/BH2000-PoC/data/scn/Beach.pcx
sdmc:/switch/BH2000-PoC/data/beachhead/Beachhead.3D
sdmc:/switch/BH2000-PoC/data/beachhead/Level_00 ... Level_60
sdmc:/switch/BH2000-PoC/data/beachhead/<textures, CLUTs, WAVs and ShapeData2>
```

`assets/loc/` is part of this repository; copy it to `data/loc/`. Everything under `data/beachhead/`, `Menus.*` and `scn/Beach.pcx` comes from your own copy of the PC game. The complete list is in [docs/GAME_DATA.md](docs/GAME_DATA.md).

## Source layout

```
src/core/bh2_engine.*                 BH2002-NX-derived engine framework / BH2000 runtime detection
src/core/bh2_engine_bh2000.cpp        BH2000 line-based geometry reader
src/core/bh2_engine_bh2000_play.cpp   WIP Level_00 preview gameplay state (not complete original logic)
src/core/bh2_level.cpp                object table / ReadGroup compatibility
src/bh2000/bh2000_level.*             BH2000 Level_xx text parser
src/render/gles_renderer.*            GLES renderer (far plane and BH2000 HUD texture compatibility)
src/audio/, src/assets/, src/platform/  reused BH2002-NX infrastructure
src/main_bh2000_poc.cpp               current entry point, menu/input/HUD/audio glue
third_party/BeachLattice/             vendored MIT asset parsers
tools/build_poc_wsl.sh                Switch NRO build
tools/bh2_engine_bh2000_render_regression.cpp  native regression
docs/                                 status, data and reverse-engineering notes
```

`src/core/bh2_engine.*` is derived from BH2002-NX and supplies the rendering/audio/platform framework. BH2000-specific data parsing and the preview gameplay layer are in the `bh2000` files. Most preview gameplay logic in `bh2_engine_bh2000_play.cpp` is **not** original BH2000 code; only the parts explicitly documented in [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md) are migrated from `Beachhead16.exe`.

## Acknowledgements

- **[BH2002-NX 1.0](https://github.com/Bonanno1234/BH2002-NX)** by Bonano (English branch): Switch platform layer, EGL/GLES2 renderer, image helpers, audio/XM infrastructure, build approach. MIT licensed; see `LICENSE`.
- **BeachLattice** by BigChungusqi: BH2000 SPR/PAL, TMAP8/RMAP8/CLUT and `.3D` parser implementations. MIT licensed; see `third_party/BeachLattice/LICENSE.txt` and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- The original **Beach Head 2000** was developed by Digital Fusion. All game assets and trademarks remain the property of their respective owners.

## License

MIT. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
