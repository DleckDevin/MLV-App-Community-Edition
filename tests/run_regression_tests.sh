#!/usr/bin/env bash
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
build_dir=$(mktemp -d "${TMPDIR:-/tmp}/mlvapp-qa-build.XXXXXX")
trap 'rm -rf "$build_dir"' EXIT

cc=${CC:-gcc}
cflags=(-std=gnu11 -O1 -g -Wall -Wextra -ffunction-sections -fdata-sections)
ldflags=(-Wl,--gc-sections)
if [[ ${SANITIZE:-0} == 1 ]]; then
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
    cflags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
    ldflags+=(-fsanitize=address,undefined)
fi

include_flags=(-I"$root_dir/src" -I"$root_dir/src/mlv" -I"$root_dir/src/processing" -I"$root_dir/src/librtprocess/src/include")

"$cc" "${cflags[@]}" "${include_flags[@]}" "$script_dir/qa_atomic_output_test.c" -o "$build_dir/atomic_output_test"
"$cc" "${cflags[@]}" "${include_flags[@]}" -c "$root_dir/src/mlv/audio_mlv.c" -o "$build_dir/audio_mlv.o"
"$cc" "${cflags[@]}" "${include_flags[@]}" -c "$script_dir/qa_audio_boundaries_test.c" -o "$build_dir/audio_boundaries_test.o"
"$cc" "${cflags[@]}" "${ldflags[@]}" "$build_dir/audio_mlv.o" "$build_dir/audio_boundaries_test.o" -pthread -lm -o "$build_dir/audio_boundaries_test"
"$cc" "${cflags[@]}" "${include_flags[@]}" -c "$root_dir/src/mlv/frame_caching.c" -o "$build_dir/frame_caching.o"
"$cc" "${cflags[@]}" "${include_flags[@]}" -c "$script_dir/qa_cache_lifecycle_test.c" -o "$build_dir/cache_lifecycle_test.o"
"$cc" "${cflags[@]}" "${ldflags[@]}" "$build_dir/frame_caching.o" "$build_dir/cache_lifecycle_test.o" -pthread -lm -o "$build_dir/cache_lifecycle_test"
"$cc" "${cflags[@]}" "${include_flags[@]}" "$script_dir/qa_mcraw_parser_test.c" \
    "$root_dir/src/mlv/mcraw/mcraw.c" "$root_dir/src/mlv/mcraw/cJSON.c" -lm -o "$build_dir/mcraw_parser_test"
"$cc" "${cflags[@]}" "${include_flags[@]}" -c "$root_dir/src/mlv/video_mlv.c" -o "$build_dir/video_mlv.o"
"$cc" "${cflags[@]}" "${include_flags[@]}" -c "$script_dir/qa_video_mlv_boundary_test.c" -o "$build_dir/video_mlv_boundary_test.o"
"$cc" "${cflags[@]}" "${ldflags[@]}" "$build_dir/video_mlv.o" "$build_dir/video_mlv_boundary_test.o" -pthread -lm -o "$build_dir/video_mlv_boundary_test"

"$build_dir/atomic_output_test"
"$build_dir/audio_boundaries_test"
"$build_dir/cache_lifecycle_test"
"$build_dir/mcraw_parser_test"
"$build_dir/video_mlv_boundary_test"

if command -v qmake6 >/dev/null 2>&1; then
    qt_build_dir="$build_dir/qt"
    mkdir -p "$qt_build_dir"
    (
        cd "$qt_build_dir"
        qmake6 "$script_dir/qt_session_model_test.pro" CONFIG+=debug
        make -j"${JOBS:-2}"
        QT_QPA_PLATFORM=offscreen ./qt_session_model_test
    )
    fcpxml_build_dir="$build_dir/qt_fcpxml"
    mkdir -p "$fcpxml_build_dir"
    (
        cd "$fcpxml_build_dir"
        qmake6 "$script_dir/qt_fcpxml_test.pro" CONFIG+=debug
        make -j"${JOBS:-2}"
        ./qt_fcpxml_test
    )
    external_tool_build_dir="$build_dir/qt_external_tool"
    mkdir -p "$external_tool_build_dir"
    (
        cd "$external_tool_build_dir"
        qmake6 "$root_dir/platform/qt/tests/ExternalToolTest.pro" CONFIG+=debug
        make -j"${JOBS:-2}"
        QT_QPA_PLATFORM=offscreen ./external-tool-test
    )
    playback_build_dir="$build_dir/qt_playback"
    mkdir -p "$playback_build_dir"
    (
        cd "$playback_build_dir"
        qmake6 "$root_dir/platform/qt/tests/PlaybackClockTest.pro" CONFIG+=debug
        make -j"${JOBS:-2}"
        QT_QPA_PLATFORM=offscreen ./playback-clock-test
    )
    export_settings_build_dir="$build_dir/qt_export_settings"
    mkdir -p "$export_settings_build_dir"
    (
        cd "$export_settings_build_dir"
        qmake6 "$root_dir/platform/qt/tests/ExportSettingsDialogTest.pro" CONFIG+=debug
        make -j"${JOBS:-2}"
        QT_QPA_PLATFORM=offscreen ./export-settings-dialog-test
    )
else
    printf '%s\n' 'SKIP: qmake6 is not installed; Qt session-model test not run.'
fi

printf '%s\n' 'All available QA regression tests passed.'
