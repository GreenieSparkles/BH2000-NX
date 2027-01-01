# Building

## Requirements

- Windows + WSL2 (the current authoring environment) or Linux for the Switch build
- devkitPro installed at `/opt/devkitpro`
- devkitA64, libnx, switch-tools, EGL/GLES2 port libraries (switch-mesa / libdrm_nouveau)
- bash
- Optional native regression: Visual Studio 2022 Build Tools (MSVC x64) with the C++ workload

## Build the NRO

From the repository root, in WSL/Linux:

```bash
bash tools/build_poc_wsl.sh
```

The script:

1. compiles every `src/**/*.cpp` except `src/main_switch.cpp` (the old BH2002-NX entry, not present in this repo);
2. compiles the vendored BeachLattice files with `-fexceptions`;
3. links a Switch ELF using libnx/EGL/GLES2;
4. runs `nacptool` and `elf2nro`.

Output:

```
release/BH2000-PoC.nro
```

This is an **NRO homebrew executable**, not an NSP. It needs hbmenu / title override with enough RAM.

`tools/build_poc_wsl.sh` is located relative to itself. If devkitPro is not at `/opt/devkitpro`, edit:

```bash
DKP=/opt/devkitpro
```

The older `build_switch.py` / `build_nsp.py` files from BH2002-NX are not included in this repository; they target the full BH2002 engine and old NRO/NSP metadata.

## Native regression (optional)

The current regression covers the BH2000 data reader, visibility/Revive tick scheduling,
Barge movement and companion slots, RotateInc animation, preview firing/score and the
victory transition. It takes the BH2000 PC data root as its argument and does not need
the original executable.

On Windows with Visual Studio 2022 Build Tools installed at the default location:

```bat
tools\build_native_tests_msvc.cmd
tools\bh2_engine_bh2000_render_regression.exe <path-to-BH2000-PC-data-root>
```

The expected final line is `PASS: BH2000 geometry conversion feeds Bh2Engine Render()`.
The build script keeps the Visual Studio `vcvars64.bat` path hard-coded; edit that one
path if your Build Tools are installed elsewhere. Native test outputs and executables are
ignored build artefacts and must not be committed.

Other source probes in `tools/`:

- `tools/bh2000_level_probe.cpp` — parse all 61 Level files.
- `tools/bh2_level_compat_probe.cpp` — check the BH2000 `ReadGroup` object bases across 61 levels.
- `tools/bh2_engine_bh2000_init_probe.cpp` — inspect BH2000 geometry/texture initialisation.
- `tools/bh2_engine_bh2000_render_probe.cpp` — print per-object draw/probe diagnostics.
- `tools/world_loader_test.cpp` — legacy triangle-batch probe.
- `tools/decode_tex_test.cpp` — decode one TMAP8/RMAP8/RGB texture to PNG via `TexParser`.
- `tools/probe_model.cpp` — print Beachhead.3D model/texture inventory.

The vendored `BeachLattice` sources are self-contained standard C++17 (except the `.u8string()` -> `.string()` C++20 compatibility change).

## Runtime data

The build does not embed BH2000 data. Set up the SD-card tree described in [GAME_DATA.md](GAME_DATA.md).

## Known build notes

- The BH2002-NX engine sources produce many harmless arithmetic warnings; they are not treated as errors.
- The current entry point does initialize a `Bh2Engine` instance for the `Level_00` preview (`main_bh2000_poc.cpp`, page 6). The older page 5 legacy slice remains as a comparison path.
- The shared `GlesRenderer` still references `Bh2Engine` declarations, so the engine sources are linked for both entry paths.
- No NRO icon/metadata workflow is maintained here; the current build has no icon.
