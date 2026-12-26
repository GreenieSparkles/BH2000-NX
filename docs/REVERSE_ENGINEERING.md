# Reverse-engineering notes

This file records the BH2000 facts that the current code relies on. It contains no game data.

## Executable

The real engine is the PE32 x86 executable `beachhead\Beachhead16.exe`, not `BH2000.exe` (launcher) or `PlayGame.exe` (7-Zip self-extractor).

The earlier comparison work found a shared lineage with BH2002: same PE layout and many common strings (`Level_0%d`, `Level_%d`, sound names), but different engine data and command sets. Initial string-xref anchors:

| Anchor | BH2000 RVA/VA | BH2002 | Result |
|---|---:|---:|---|
| `BeachheadIn` | 0x425a3d | 0x429058 | similar small I/O function; mnemonic ratio ~0.43 |
| `BeachheadOut` | 0x425c17 | 0x4291b5 | mnemonic ratio ~0.71 |
| `Level_0%d` | 0x425cbb | 0x429201 | large init function; low mnemonic similarity |
| `Beachhead.3D` / `Geometry.3D` | 0x42658b | 0x425391 | large loader; ~0.15 sequence ratio |

These are preliminary anchors, not a full function-graph mapping.

## Levels

`Level_00` .. `Level_60` are plain-text BH2000 mission scripts (61 files). Commands actually present:

- `Ammo a b c` (3 args in BH2000; BH2002 uses 4)
- `Time n`
- `Aggression a b c d`
- `Artillery n`
- `Object <type>`
- `ObjectInc` (no args)
- `Visible n`
- `Delay n`
- `Revive n`
- `End`

Object types used in Level_00: `Barge`, `Tank`, `APC`, `Bomber`, `Jet`, `Helicopter1`, `Helicopter2`, `C130`.

Parsing is line-based. `Level_14` has a line consisting of `Visible` with no value; the line parser treats it as 0 (do not consume the next line as its argument).

## Geometry (`Beachhead.3D`)

- Plain text POLY script.
- Model blocks are delimited by `/** Name **/`.
- Common directives include `Object`, `ObjectInc`, `ObjectEnd`, `PolyType`, `Texture`, `Polygon`, `Translate`, `Rotate`, `Scale`, `Instance`, `InstanceTxtr`, `Copy`, `Link`, `Clut*`, `TextureMap*`, `BoundingVol`, `Visible`.
- 194 model blocks and 46 texture-table entries were parsed by BeachLattice `ModelParser`.

Vertex layouts seen in the file:

```
x y z u v
x y z nx ny nz u v
```

The 8-number layout is used by models such as Barge1A. BeachLattice rc-1 only handled the 5-number layout and read normals as UVs; this repository's vendored modelparser fixes that.

`Texture N` is persistent parser state: a texture set before a `PolyType` or even before a new block applies to following parts until another `Texture` appears. For example a `Texture 3` just before `/** NewTerrain **/` gives most terrain parts texture 3; a later `Texture 471` switches some to terrain 512. The original BeachLattice parser kept texture only on the immediately following part and lost most terrain texture indices.

Scene block transforms (for example `Barge1A`: translate 0 0 -6000) are stored on sub-object parts by the model parser. The current world builder applies the part transform for static blocks and intentionally leaves Barge local so the game can move it.

## SPR / PAL

- `.spr` starts with u32 byte size `F` of the offset table (`M = F/4` frame offsets). Valid drawable records have type 4/5/20/21 with `u16 width`, `u16 height`, `u8 palette index` and a packed stream after a 6-byte header.
- Pixel stream is a skip/run RLE:
  - count byte; if high bit set, next byte is combined: `((first << 8) | second) & 0x7FFF`
  - `SKIP n` transparent pixels, then `RUN n` literal palette indices.
- `.pal` is an offset-table file; each palette block starts with a u16 whose low 15 bits are the color count (typically `0x8100` -> 256 colors) followed by RGB triplets.
- `Menus.spr`: 100 directory slots, 32 drawable frames; `Menus.pal`: 15 palettes.
- Frames 10/11/12/13/14 are the QUIT/CREDITS/OPTIONS/PLAY/HELP button labels; 0/1/2/3 are the menu list/help/etc.

Vendored BeachLattice `texparser.cpp` handles these formats; the earlier code uses `Menus.spr/Menus.pal` to compose the menu.

## Textures

- `.tmap8`, `.rmap8`, `.hmap`, `.tmap32`, `.clut`, `.RGB` are supported by BeachLattice `TexParser`; `.RGB` is an RGB565-type header/pixel format used for vehicles (decoded as `RGB555 256x256` for Barge256x256.RGB).
- TMAP8 textures need a matching CLUT. `SkyTop1024x1024.tmap8`, `SkyCylinder1024x256.tmap8`, `Ocean512x256.tmap8`, `Terrain1024x1024.tmap8`, `Terrain512x512.tmap8`, `SkyCylinder128x64.tmap8`, `ConcreteTop256x256.tmap8` and Barge256x256.RGB have all decoded successfully with the vendored parser.

## What is still unknown / unverified

- The exact original object index ranges and runtime semantics for each Level_00 `Object` group.
- How `Visible`, `Delay`, `Revive` map to the original timing/scheduling.
- Original turret/camera setup beyond the current approximate `(0, 800, 0)` camera.
- Full control flow of the original BH2000 engine; Ghidra-level function matching is still pending.
