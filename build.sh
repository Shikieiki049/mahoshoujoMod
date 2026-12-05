#!/bin/sh
# DredMod full build: art -> data.win (UTMT) -> proxy dll -> language files -> stage into build/stage
# Requires the vanilla CAB extracted in work/cab (see tools/extract script / installer).
set -e
ROOT=$(cd "$(dirname "$0")" && pwd); cd "$ROOT"
PY=${PY:-/c/fz/python/python}
CAB=work/cab
STAGE=build/stage
rm -rf "$STAGE"; mkdir -p "$STAGE/DredMod" build/mod
# 1. data.win from the inner exe
"$PY" src/tools/extract_wad.py "$CAB/Dredgers.exe" work/data.win
# 2. art
"$PY" src/art/gen_art.py
# 3. sprites into data.win
DREDMOD_ATLAS="$(cygpath -w build/art/atlas.json)" DREDMOD_IDS="$(cygpath -w $STAGE/DredMod/sprite_ids.txt)" \
  tools/utmtcli/UndertaleModCli.exe load work/data.win -s src/utmt/add_sprites.csx -o "$STAGE/DredMod/data.win" -f < /dev/null | grep "DredMod:"
# 4. dll
sh src/dll/build.sh
cp build/d3dx9_43.dll "$STAGE/d3dx9_43.dll"
cp src/config/config.ini "$STAGE/DredMod/config.ini"
# 4b. sound effects (synthesised, our own)
"$PY" src/sfx/gen_sfx.py "$STAGE/DredMod/sfx" > /dev/null
# 5. language files = vanilla + appended mod sections (UTF-8, CRLF like the originals).
#    The runner moves Languages@XX@File.ini into Languages/XX/File.ini on first start and then
#    only reads the folder, so the mod ships the folder layout.
for f in src/lang/*.ini; do
  b=$(basename "$f"); lang=${b%%@*}; file=${b#*@}
  mkdir -p "$STAGE/Languages/$lang"; dst="$STAGE/Languages/$lang/$file"
  cp "$CAB/Languages@$b" "$dst"
  "$PY" src/tools/append_ini.py "$dst" "$f"
done
echo "stage ready: $STAGE"; find "$STAGE" -type f | xargs ls -la
