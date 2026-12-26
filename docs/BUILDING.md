# Building

## Requirements

- Windows + WSL2 (the current authoring environment) or Linux
- devkitPro installed at `/opt/devkitpro`
- devkitA64, libnx, switch-tools, EGL/GLES2 port libraries (switch-mesa / libdrm_nouveau)
- bash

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

## Native probes (optional)

Native C++ probes can be compiled with a host compiler. They take game data paths on the command line.

- `tools/bh2000_level_probe.cpp` — parse all 61 Level files.
- `tools/world_loader_test.cpp` — build the static/barge triangle batches and print counts.
- `tools/decode_tex_test.cpp` — decode one TMAP8/RMAP8/RGB texture to a PNG via `TexParser`.
- `tools/probe_model.cpp` — print Beachhead.3D model/texture inventory.

The vendored `BeachLattice` sources are self-contained standard C++17 (except the `.u8string()` -> `.string()` C++20 compatibility change).

## Runtime data

The build does not embed BH2000 data. Set up the SD-card tree described in [GAME_DATA.md](GAME_DATA.md).

## Known build notes

- The BH2002-NX engine sources produce many harmless arithmetic warnings; they are not treated as errors.
- The current main does not initialize the BH2002 engine, but its code is linked because the shared `GlesRenderer` contains methods that reference it.
- No NRO icon/metadata workflow is maintained here; the current build has no icon.
