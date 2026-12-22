#!/bin/sh

set -eu

fail()
{
    printf '%s: %s\n' "${0##*/}" "$1" >&2
    exit 1
}

usage()
{
    printf 'Usage: %s [blend-file] [png-output] [icns-output]\n' "${0##*/}" >&2
    exit 2
}

[ "$#" -le 3 ] || usage

script_dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
blend_file=${1:-"$script_dir/icon.blend"}
png_output=${2:-"$script_dir/icon.png"}
icns_output=${3:-"$script_dir/icon.icns"}

[ -f "$blend_file" ] || fail "Blend file not found: $blend_file"

blender=${BLENDER:-}
if [ -n "$blender" ]; then
    case "$blender" in
        */*) [ -x "$blender" ] || fail "Blender is not executable: $blender" ;;
        *) command -v "$blender" >/dev/null 2>&1 || fail "Blender command not found: $blender"; blender=$(command -v "$blender") ;;
    esac
elif [ -x /Applications/Blender.app/Contents/MacOS/blender ]; then
    blender=/Applications/Blender.app/Contents/MacOS/blender
elif command -v blender >/dev/null 2>&1; then
    blender=$(command -v blender)
else
    fail "Blender not found; set BLENDER to its executable path"
fi

png_dir=$(dirname "$png_output")
icns_dir=$(dirname "$icns_output")
[ -d "$png_dir" ] || fail "PNG output directory not found: $png_dir"
[ -d "$icns_dir" ] || fail "ICNS output directory not found: $icns_dir"

render_dir=$(mktemp -d "${TMPDIR:-/tmp}/mlvapp-icon-render.XXXXXX") || fail "Unable to create a render directory"
tmp_png="$png_output.tmp.$$"
tmp_icns="$icns_output.tmp.$$"

cleanup()
{
    rm -rf "$render_dir"
    rm -f "$tmp_png" "$tmp_icns"
}
trap cleanup EXIT HUP INT TERM

"$blender" -b "$blend_file" -o "$render_dir/icon#" -f 1

rendered_png=
for candidate in "$render_dir"/icon*.png; do
    [ -f "$candidate" ] || continue
    [ -z "$rendered_png" ] || fail "Blender produced more than one PNG"
    rendered_png=$candidate
done
[ -n "$rendered_png" ] || fail "Blender did not produce a PNG"
[ -s "$rendered_png" ] || fail "Blender produced an empty PNG"

"$script_dir/png2icns.sh" "$rendered_png" "$tmp_icns"
cp "$rendered_png" "$tmp_png"
[ -s "$tmp_png" ] || fail "Unable to stage the PNG output"
[ -s "$tmp_icns" ] || fail "Unable to stage the ICNS output"

mv "$tmp_png" "$png_output"
mv "$tmp_icns" "$icns_output"
