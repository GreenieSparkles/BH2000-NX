# BH2000-NX

A work-in-progress, fan-made native Nintendo Switch port / reimplementation of **Beach Head 2000** (Digital Fusion, 2000), built with C++20, OpenGL ES 2.0 and libnx.

This is an independent research project. It is not affiliated with, endorsed by or sponsored by Digital Fusion, the original game's publishers, or the BH2002-NX project.

> **No copyrighted BH2000 game data is included in this repository.** You must own the original PC game and supply its data files yourself. See [docs/GAME_DATA.md](docs/GAME_DATA.md).

## Current status

This is a **playable 3D vertical slice**, not the full game.

Implemented in the current working branch:

- Real BH2000 `Beachhead.3D` geometry rendered on Switch:
  - Sky dome / ocean / clouds
  - NewTerrain
  - MyBunker
  - Barge1A target
- Real BH2000 TMAP8 / RGB textures with CLUTs
- First-person turret camera; right stick aim
- `ZR` / `A` fire with hit scan, miss/hit crosshair feedback
- A Barge target approaching from sea, looping until hit
- `Level_00` data is parsed for Ammo, Time, Aggression and Barge count
- Basic HUD: score, targets remaining, ammo, countdown
- Main menu using real `Menus.spr` / `Menus.pal` and `Beach.pcx`
- `B` toggles between the 3D scene and the menu
- BH2000 Level script parser (all 61 `Level_00`..`Level_60` parse)
- BH2000 SPR/PAL and TMAP8/RMAP8/CLUT decoders (vendored MIT BeachLattice code)

Not yet implemented:

- Real Level_00 wave scheduling (`Visible`, `Delay`, `Revive`, groups)
- Multiple simultaneous targets or other unit types (Tank, APC, aircraft, etc.)
- Damage model, vehicle AI, sound effects, music, saves, weapon selection
- Full BH2000 game logic or all 61 levels

See [docs/PORT_STATUS.md](docs/PORT_STATUS.md) for details.

## Screenshots

Real Switch capture from the 3D test demo (2026-12-26):

![BH2000-NX — main menu](docs/media/screenshot-01-menu.png)

![BH2000-NX — LEVEL 00 briefing](docs/media/screenshot-02-level00.png)

![BH2000-NX — 3D gameplay](docs/media/screenshot-03-gameplay.png)

![BH2000-NX — 3D gameplay with score](docs/media/screenshot-04-gameplay-score.png)

## Demo video

[![BH2000-NX 3D test demo video](docs/media/screenshot-03-gameplay.png)](docs/media/bh2000-nx-3d-demo-2026-12-26.mp4)

A 30-second capture of the 3D test demo (2026-12-26): the reimplemented BH2000 3D scene running on a Nintendo Switch.

[Watch / download the demo video (mp4, ~18 MB)](docs/media/bh2000-nx-3d-demo-2026-12-26.mp4)

## Controls

| Input | Action |
|---|---|
| Right Stick | Aim |
| ZR or A | Fire |
| B | Toggle 3D scene / menu |
| A on menu pages | Next menu page |
| Plus | Exit |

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

Output: `release/BH2000-PoC.nro`

The test NRO is a Nintendo Switch homebrew NRO, not an NSP. Launch it from hbmenu.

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
sdmc:/switch/BH2000-PoC/data/beachhead/Level_00
sdmc:/switch/BH2000-PoC/data/beachhead/<textures and clut files>
```

`assets/loc/` is part of this repository; copy it to `data/loc/`.
Everything under `data/beachhead/`, `Menus.*` and `scn/Beach.pcx` comes from your own copy of the PC game.
The complete list is in [docs/GAME_DATA.md](docs/GAME_DATA.md).

## Source layout

```
src/main_bh2000_poc.cpp          Current entry point / vertical slice
src/bh2000/bh2000_level.*        BH2000 Level_xx text parser
src/bh2000/bh2000_world.*        Beachhead.3D -> GLES triangle batches
src/render/gles_renderer.*       BH2002-NX GLES renderer + DrawWorldTriangles
src/assets/, src/audio/, src/core/, src/platform/  reused BH2002-NX infrastructure
third_party/BeachLattice/        vendored MIT asset parsers
tools/build_poc_wsl.sh           Switch NRO build
tools/*.cpp                      native parser/decoder probes
docs/                            design, data and reverse-engineering notes
```

The current entry point is `src/main_bh2000_poc.cpp`. `src/core/bh2_engine.*` is BH2002 game logic retained because the shared GLES renderer still references it; it is not BH2000 logic and is not initialized by the current entry point.

## Acknowledgements

- **[BH2002-NX 1.0](https://github.com/Bonanno1234/BH2002-NX)** by Bonano (English branch): Switch platform layer, EGL/GLES2 renderer, image helpers, audio/XM infrastructure, build approach. MIT licensed; see `LICENSE`.
- **BeachLattice** by BigChungusqi: BH2000 SPR/PAL, TMAP8/RMAP8/CLUT and `.3D` parser implementations. MIT licensed; see `third_party/BeachLattice/LICENSE.txt` and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- The original **Beach Head 2000** was developed by Digital Fusion. All game assets and trademarks remain the property of their respective owners.

## License

MIT. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
