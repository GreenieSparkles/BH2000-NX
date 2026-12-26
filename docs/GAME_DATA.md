# Runtime game data

BH2000-NX does not ship any original Beach Head 2000 data. The paths below assume the original PC files are owned by you and that the Switch SD card has a `BH2000-PoC` folder.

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

Source folder names are relative to the BH2000 installation. The main source directory is usually the game's `beachhead\` folder.

```
data/Menus.spr                  <- <BH2000>/Menus.spr
data/Menus.pal                  <- <BH2000>/Menus.pal
data/scn/Beach.pcx              <- <BH2000>/scn/Beach.pcx
data/beachhead/Beachhead.3D     <- <BH2000>/beachhead/Beachhead.3D
data/beachhead/Level_00         <- <BH2000>/beachhead/Level_00
```

World textures and palettes (all directly inside `data/beachhead/`):

```
SkyTop1024x1024.tmap8         SkyTop.clut
SkyCylinder1024x256.tmap8     SkyCylinder.clut
Ocean512x256.tmap8            Ocean.clut
Terrain1024x1024.tmap8        Terrain1024.clut
Barge256x256.RGB
Terrain512x512.tmap8          Terrain512.clut
SkyCylinder128x64.tmap8       SkyCylinder128.clut
ConcreteTop256x256.tmap8      ConcreteTop.clut
```

The old static-menu experiments also used `data/scn/Name.pcx` and `data/scn/Open.pcx`; the current entry point no longer needs them.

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
      Level_00
      Barge256x256.RGB
      SkyTop1024x1024.tmap8
      SkyTop.clut
      ... (remaining texture/clut pairs)
```

`data/`, `*.tmap8`, `*.spr`, `*.pal`, `*.RGB`, `*.3D`, `Level_*` are intentionally excluded by `.gitignore`.
