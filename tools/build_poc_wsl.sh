#!/bin/bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BASE="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD="$BASE/build_poc"
OUT="$BASE/release"
DKP=/opt/devkitpro
export DEVKITPRO="$DKP"
CXX="$DKP/devkitA64/bin/aarch64-none-elf-g++"
mkdir -p "$BUILD/obj" "$OUT"
CXXFLAGS=(
  -std=c++20 -O2 -Wall -Wno-unused-parameter -Wno-unused-variable -Wno-sign-compare -Wno-switch
  -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
  -ffunction-sections -fdata-sections -fexceptions -fno-rtti -D__SWITCH__
  -I"$BASE/src" -I"$BASE/third_party/BeachLattice/src" -I"$DKP/libnx/include" -I"$DKP/portlibs/switch/include"
)
LDFLAGS=(
  "-specs=$DKP/libnx/switch.specs" -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
  -Wl,--gc-sections
  "-L$DKP/libnx/lib" "-L$DKP/portlibs/switch/lib"
  -lEGL -lGLESv2 -lglapi -ldrm_nouveau -lnx -lm
)
OBJS=()
while IFS= read -r -d '' s; do
  rel=${s#"$BASE/src/"}; obj="$BUILD/obj/${rel//\//_}.o"
  mkdir -p "$(dirname "$obj")"
  echo "[CXX] $rel"
  "$CXX" "${CXXFLAGS[@]}" -c "$s" -o "$obj"
  OBJS+=("$obj")
done < <(find "$BASE/src" -name '*.cpp' ! -name 'main_switch.cpp' -print0 | sort -z)
for s in "$BASE/third_party/BeachLattice/src/texparser.cpp" "$BASE/third_party/BeachLattice/src/modelparser.cpp" "$BASE/third_party/BeachLattice/src/bl_types.cpp"; do
  rel="beachlattice_$(basename "$s")"; obj="$BUILD/obj/$rel.o"
  echo "[CXX] third_party/BeachLattice/$rel"
  # bl_types.h uses try/catch in toInt(); this third-party code needs exceptions.
  "$CXX" "${CXXFLAGS[@]}" -fexceptions -c "$s" -o "$obj"
  OBJS+=("$obj")
done
ELF="$BUILD/BH2000-PoC.elf"
echo "[LD] BH2000-PoC.elf"
"$CXX" "${OBJS[@]}" "${LDFLAGS[@]}" -o "$ELF"
NACP="$BUILD/BH2000-PoC.nacp"
"$DKP/tools/bin/nacptool" --create "BH2000 PoC" "一个没有人看的UP主" "0.1.0" "$NACP"
NRO="$OUT/BH2000-PoC.nro"
"$DKP/tools/bin/elf2nro" "$ELF" "$NRO" --nacp="$NACP"
ls -lh "$NRO"
