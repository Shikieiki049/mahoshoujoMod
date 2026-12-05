#!/bin/sh
# Copy build/stage into the local test install (work/test). Breaks hardlinks to work/cab first.
cd /c/fz/claudemenu/DredgersMod/work/test || exit 1
rm -f Languages/CN/Ability_Strings.ini Languages/CN/Class_Strings.ini Languages/DE/Ability_Strings.ini Languages/DE/Class_Strings.ini
cp -r ../../build/stage/Languages . && cp ../../build/stage/d3dx9_43.dll . && cp -r ../../build/stage/DredMod/* DredMod/ && echo deployed
