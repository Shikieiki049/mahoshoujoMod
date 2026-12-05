#!/bin/sh
# autotest in windowed 1280x720 mode (the user's fullscreen setting is restored afterwards)
D="$LOCALAPPDATA/Dredgers"; cp "$D/settings.ini" "$D/settings.ini.atbak"
sed -i 's/fullscreen="1.000000"/fullscreen="0.000000"/' "$D/settings.ini"
powershell -ExecutionPolicy Bypass -File tools/autotest.ps1 "$@" 2>&1 | tail -3
cp "$D/settings.ini.atbak" "$D/settings.ini"
