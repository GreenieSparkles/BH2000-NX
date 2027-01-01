# Runtime game data

BH2000-NX does not ship any original Beach Head 2000 data. You must own a legal PC copy of **Beach Head 2000** and supply its files yourself. The paths below assume the Switch SD-card folder is `BH2000-PoC`.

Runtime root on the Switch:

```
sdmc:/switch/BH2000-PoC/
```

## Files copied from this repository

Copy `assets/loc/` to `data/loc/`:

```
data/loc/font.tga
data/loc/glyphs.csv
```

These two files come from the MIT-licensed BH2002-NX source distribution and are present in this repository's `assets/loc/`.

## Files from your own Beach Head 2000 PC installation

The current preview reads the BH2000 `beachhead/` data tree. The safest setup is to copy the entire original `beachhead/` folder as-is, plus the menu/campaign assets used by the existing menu:

```
data/Menus.spr                  <- <BH2000>/Menus.spr
data/Menus.pal                  <- <BH2000>/Menus.pal
data/scn/Beach.pcx              <- <BH2000>/scn/Beach.pcx
data/beachhead/                 <- <BH2000>/beachhead/  (full folder)
```

The `beachhead/` folder must contain at least:

```
Beachhead.3D
ShapeData2
Level_00 ... Level_60                 (all 61 BH2000 mission scripts)
*.tmap8 / *.rmap8 / *.tmap32 / *.hmap / *.clut / *.RGB
*.wav                                  (BH2000 combat/menu sounds used by the preview)
Beach.xm                               (BH2000 background music)
```

The current working test tree has 175 BH2000 files under `beachhead/` plus `Beach.xm` (176 total), and 184 files in the complete data tree. Do not rename the original files. Only a subset is used by the current preview, but keeping the whole folder is required for later work and avoids missing dependencies.

The old static-menu experiments also used `data/scn/Name.pcx` and `data/scn/Open.pcx`; the current entry point no longer requires them.

## Resulting tree

```
sdmc:/switch/BH2000-PoC/
  BH2000-PoC.nro
  data/
    Menus.spr
    Menus.pal
    scn/Beach.pcx
    loc/font.tga
    loc/glyphs.csv
    beachhead/
      Beachhead.3D
      ShapeData2
      Beach.xm
      Level_00
      ...
      Level_60
      Barge256x256.RGB
      SkyTop1024x1024.tmap8
      SkyTop.clut
      ... (remaining textures, CLUTs and WAVs)
```

`data/`, `*.tmap8`, `*.spr`, `*.pal`, `*.RGB`, `*.3D`, `Level_*`, `*.xm` and `*.wav` are intentionally excluded by `.gitignore`. Never commit game data or derived previews.
