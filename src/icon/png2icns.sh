#!/bin/sh

set -eu

fail()
{
    printf '%s: %s\n' "${0##*/}" "$1" >&2
    exit 1
}

usage()
{
    printf 'Usage: %s input.png output.icns\n' "${0##*/}" >&2
    exit 2
}

[ "$#" -eq 2 ] || usage

input=$1
output=$2
[ -f "$input" ] || fail "Input PNG not found: $input"
command -v sips >/dev/null 2>&1 || fail "sips is required; this script runs on macOS"
command -v iconutil >/dev/null 2>&1 || fail "iconutil is required; this script runs on macOS"

output_dir=$(dirname "$output")
[ -d "$output_dir" ] || fail "Output directory not found: $output_dir"

iconset_dir=$(mktemp -d "$output_dir/.mlvapp-iconset.XXXXXX") || fail "Unable to create an iconset directory"
tmp_output="$output_dir/.${output##*/}.tmp.$$"

cleanup()
{
    rm -rf "$iconset_dir"
    rm -f "$tmp_output"
}
trap cleanup EXIT HUP INT TERM

make_icon()
{
    size=$1
    name=$2
    destination="$iconset_dir/$name"
    cp "$input" "$destination"
    sips -Z "$size" "$destination" >/dev/null
}

make_icon 1024 icon_512x512@2x.png
make_icon 512 icon_512x512.png
cp "$iconset_dir/icon_512x512.png" "$iconset_dir/icon_256x256@2x.png"
make_icon 256 icon_256x256.png
cp "$iconset_dir/icon_256x256.png" "$iconset_dir/icon_128x128@2x.png"
make_icon 128 icon_128x128.png
make_icon 64 icon_64x64.png
cp "$iconset_dir/icon_64x64.png" "$iconset_dir/icon_32x32@2x.png"
make_icon 32 icon_32x32.png
cp "$iconset_dir/icon_32x32.png" "$iconset_dir/icon_16x16@2x.png"
make_icon 16 icon_16x16.png

iconutil -c icns "$iconset_dir" -o "$tmp_output"
[ -s "$tmp_output" ] || fail "iconutil did not produce an ICNS file"

mv "$tmp_output" "$output"
