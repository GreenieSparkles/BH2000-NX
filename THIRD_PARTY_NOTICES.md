# Third-party notices

This repository is a modified BH2002-NX codebase with BH2000-specific additions. The repository-level MIT license is in `LICENSE` (Copyright (c) 2026 Bonano).

## BH2002-NX 1.0 — Bonano

- Purpose in this repository: Switch EGL/GLES2 platform layer, GLES renderer, image helpers, audio/XM code, build conventions, and the base `src/core`, `src/assets`, `src/audio`, `src/platform` trees.
- License: MIT. The original `LICENSE` file (Copyright (c) 2026 Bonano) is kept at the repository root.
- Status: this project is an independent fork/derivative and is not affiliated with or endorsed by the original author.

## BeachLattice (rc-1) — BigChungusqi

- Source: https://github.com/BigChungusqi/BeachLattice
- License: MIT — the upstream license text is retained at `third_party/BeachLattice/LICENSE.txt` exactly as supplied.
- Vendored files: `src/bl_types.cpp`, `src/bl_types.h`, `src/texparser.cpp`, `src/texparser.h`, `src/modelparser.cpp`, `src/modelparser.h`.
- Purpose: BH2000 resource decoding — SPR/PAL, TMAP8/RMAP8/CLUT/TMAP32/HMAP, and Beachhead `.3D` model parsing.

BH2000-NX local modifications to the vendored files:

1. C++20 toolchain compatibility: `.u8string()` -> `.string()` (texparser, modelparser).
2. BH2000 8-value vertex layout (`x y z nx ny nz u v`) now reads UV from fields 6/7 in modelparser.
3. Model parser treats `Texture N` as persistent parser state across `PolyType` and blocks (fixes missing terrain texture indices).
4. Build uses `-fexceptions` for the vendored code (the upstream `toInt` uses try/catch).

## Toolchain / SDKs

- devkitPro (devkitA64, libnx, switch-tools, EGL/GLES2, Mesa/Nouveau switch port libraries) — not vendored; install separately under the terms of those projects.
- The original Beach Head 2000 PC game data is **not** included and remains the copyright of its owners.

## Game content

`Beach Head 2000`, `Beachhead.3D`, `Beach.xm`, sprite and texture files and related names belong to Digital Fusion and their respective rights holders. This repository contains no original BH2000 art, audio, level scripts or executables.
