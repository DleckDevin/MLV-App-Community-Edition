#!/bin/sh
set -eu

fail()
{
    printf '%s: %s\n' "$(basename "$0")" "$*" >&2
    exit 1
}

SCRIPT_DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
APP_DIR=${MLVAPP_APP_DIR:-"$SCRIPT_DIR/app/Mlvapp fork testing 404.app"}
case "$APP_DIR" in
    /*) ;;
    *) APP_DIR="$PWD/$APP_DIR" ;;
esac
APP_PARENT=$(dirname "$APP_DIR")
APP_NAME=$(basename "$APP_DIR")
OUTPUT_DIR=${MLVAPP_OUTPUT_DIR:-"$PWD"}
VERSION=${MLVAPP_VERSION:-1.16.0}
CREATE_DMG=${MLVAPP_CREATE_DMG:-"$SCRIPT_DIR/create-dmg-master/create-dmg"}
BACKGROUND=${MLVAPP_DMG_BACKGROUND:-"$SCRIPT_DIR/dmg-background.png"}
ARCH=${MLVAPP_ARCH:-}
REQUIRE_HELPERS=${MLVAPP_REQUIRE_HELPERS:-1}

case "$VERSION" in
    ''|*[!A-Za-z0-9._+-]*) fail "MLVAPP_VERSION contains unsafe filename characters: $VERSION" ;;
esac
case "$ARCH" in
    ''|x86_64|arm64) ;;
    *) fail "MLVAPP_ARCH must be x86_64 or arm64" ;;
esac
case "$REQUIRE_HELPERS" in
    0|1) ;;
    *) fail "MLVAPP_REQUIRE_HELPERS must be 0 or 1" ;;
esac

[ -d "$OUTPUT_DIR" ] || fail "output directory does not exist: $OUTPUT_DIR"
[ -d "$APP_DIR/Contents" ] || fail "app bundle is missing Contents: $APP_DIR"
[ -f "$APP_DIR/Contents/Info.plist" ] || fail "app bundle is missing Contents/Info.plist"
[ -x "$APP_DIR/Contents/MacOS/Mlvapp fork testing 404" ] || fail "app bundle executable is missing or not executable"
[ -f "$BACKGROUND" ] || fail "DMG background is missing: $BACKGROUND"
[ -x "$CREATE_DMG" ] || fail "create-dmg is missing or not executable: $CREATE_DMG"

APP_ICON=
for icon_name in MLVAPP.icns "MLV App.icns"; do
    if [ -f "$APP_DIR/Contents/Resources/$icon_name" ]; then
        APP_ICON="$APP_DIR/Contents/Resources/$icon_name"
        break
    fi
done
[ -n "$APP_ICON" ] || fail "app bundle is missing MLVAPP.icns or MLV App.icns"

if [ "$REQUIRE_HELPERS" -eq 1 ]; then
    for helper_name in ffmpeg raw2mlv; do
        helper_path="$APP_DIR/Contents/MacOS/$helper_name"
        [ -x "$helper_path" ] || fail "app bundle helper is missing or not executable: $helper_name"
    done
fi

check_architecture()
{
    binary_path=$1

    [ -n "$ARCH" ] || return 0
    command -v lipo >/dev/null 2>&1 || fail "MLVAPP_ARCH requires lipo to be available"
    binary_architectures=$(lipo -archs "$binary_path") || fail "could not inspect architecture: $binary_path"
    case " $binary_architectures " in
        *" $ARCH "*) ;;
        *) fail "$binary_path does not contain the requested $ARCH architecture (found: $binary_architectures)" ;;
    esac
}

check_architecture "$APP_DIR/Contents/MacOS/Mlvapp fork testing 404"
if [ "$REQUIRE_HELPERS" -eq 1 ]; then
    check_architecture "$APP_DIR/Contents/MacOS/ffmpeg"
    check_architecture "$APP_DIR/Contents/MacOS/raw2mlv"
fi

if [ "$(uname -s 2>/dev/null || printf unknown)" = Darwin ] && command -v plutil >/dev/null 2>&1; then
    plutil -lint "$APP_DIR/Contents/Info.plist" >/dev/null || fail "Info.plist is not valid: $APP_DIR/Contents/Info.plist"
    bundle_version=$(plutil -extract CFBundleShortVersionString raw -o - "$APP_DIR/Contents/Info.plist") ||
        fail "Info.plist is missing CFBundleShortVersionString"
    [ "$bundle_version" = "$VERSION" ] ||
        fail "bundle version $bundle_version does not match MLVAPP_VERSION $VERSION"
fi

if [ -n "$ARCH" ]; then
    OUTPUT="$OUTPUT_DIR/Mlvapp-fork-testing-404-${VERSION}-macos-${ARCH}.dmg"
else
    OUTPUT="$OUTPUT_DIR/Mlvapp-fork-testing-404.${VERSION}.OSX.dmg"
fi
TEMP_OUTPUT="$OUTPUT.tmp.$$"
cleanup()
{
    if [ -n "$TEMP_OUTPUT" ]; then
        rm -f "$TEMP_OUTPUT"
    fi
}
trap cleanup EXIT HUP INT TERM

if ! "$CREATE_DMG" \
    --volname "Mlvapp fork testing 404 experimental snapshot ${VERSION}" \
    --volicon "$APP_ICON" \
    --background "$BACKGROUND" \
    --window-pos 200 120 \
    --window-size 660 400 \
    --icon-size 100 \
    --icon "$APP_NAME" 165 175 \
    --hide-extension "$APP_NAME" \
    --app-drop-link 495 175 \
    "$TEMP_OUTPUT" \
    "$APP_PARENT/"
then
    fail "create-dmg failed"
fi

[ -f "$TEMP_OUTPUT" ] || fail "create-dmg completed without producing $TEMP_OUTPUT"
mv -f "$TEMP_OUTPUT" "$OUTPUT"
TEMP_OUTPUT=
printf 'Created %s\n' "$OUTPUT"
