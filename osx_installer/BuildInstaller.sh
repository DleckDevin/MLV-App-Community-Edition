#!/bin/sh
set -eu
#Copy deployed "MLV App.app" to ./App directory before running this
#Copy content from create-dmg (https://github.com/andreyvit/create-dmg) to ./create-dmg-master
VERSION="${MLVAPP_VERSION:-1.16.0}"
OUTPUT="MLVAppCE.${VERSION}.OSX.dmg"
test ! -f "$OUTPUT" || rm "$OUTPUT"
create-dmg-master/create-dmg \
--volname "MLV App CE ${VERSION} Installer" \
--volicon "app/MLV App.app/Contents/Resources/MLVAPP.icns" \
--background "dmg-background.png" \
--window-pos 200 120 \
--window-size 660 400 \
--icon-size 100 \
--icon "MLV App.app" 165 175 \
--hide-extension "MLV App.app" \
--app-drop-link 495 175 \
"$OUTPUT" \
"./app/"
