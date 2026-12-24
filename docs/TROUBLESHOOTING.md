# Troubleshooting

When reporting a problem, include the exact Mlvapp fork testing 404 snapshot version, operating system, Qt major version, CPU architecture, whether the build came from an artifact or source, the selected export path, and the first relevant error message. Never attach footage unless you have permission to share it. This snapshot is experimental and unmaintained.

## The application does not start

- For an experimental Linux AppImage, use a disposable copy, grant execute permission once with `chmod +x Mlvapp-fork-testing-404-*-linux-x86_64.AppImage`, and launch that file directly. The artifact is not a supported upgrade.
- On Linux, run the binary from a terminal so loader and Qt messages are visible: `./mlvapp` or `mlvapp` after `make install`.
- On Windows, keep the Qt deployment DLLs, MinGW runtime, OpenSSL DLLs, `ffmpeg.exe`, and `raw2mlv.exe` in the packaged directory. A bare `MLVApp.exe` copied out of the release folder is incomplete.
- On macOS, launch the application bundle as a disposable experimental snapshot. If macOS reports that the app cannot be opened, check the system security prompt and verify that the app was deployed with `macdeployqt`.
- If the failure is a missing shared library, rebuild or package with the same Qt kit used to build the executable. Do not mix Qt 5 and Qt 6 runtime libraries.

For Qt plugin diagnostics, use:

```sh
QT_DEBUG_PLUGINS=1 ./mlvapp 2>qt-plugins.log
```

## FFmpeg cannot be found

Most video and audio exports call an external FFmpeg executable.

- **Linux source build:** non-AppImage builds look for `ffmpeg` on `PATH`. Run `make install` from the build directory, then `export PATH="$HOME/bin:$PATH"`, or install a compatible `ffmpeg` yourself.
- **Linux AppImage:** the CI package places FFmpeg under the AppImage's `usr/bin` directory. If you extracted the AppImage to install focus-pixel maps or inspect its contents, keep `ffmpeg` in the extracted `usr/bin` directory.
- **Windows:** keep `ffmpeg.exe` beside `MLVApp.exe`.
- **macOS:** the qmake post-link step places `ffmpeg` inside the application bundle. Re-run the post-link build or restore the file if it was removed.

Check the tool independently:

```sh
ffmpeg -version
```

If the application still reports that it cannot find FFmpeg, check that the executable name is exactly `ffmpeg` on Unix or `ffmpeg.exe` on Windows, that it is executable, and that you are launching the same copy you packaged.

## Transcode and Import is missing

`File > Transcode and Import` is hidden unless the application detects `raw2mlv`.

- On Windows, put `raw2mlv.exe` beside `MLVApp.exe`.
- On macOS, put `raw2mlv` inside the application bundle's `Contents/MacOS/` directory.
- On Linux, use the installed layout from `make install`, which puts `mlvapp` and `raw2mlv` in `$HOME/bin`. A source build launched from another directory may not show the action even if a separate `raw2mlv` is on `PATH`.

The repository's `raw2mlv` archives are under `platform/qt/raw2mlv/`. Use the archive matching the platform and architecture; do not rename a Windows binary to make it executable on Unix.

## Linux audio or Qt plugin failures

Audio playback uses Qt Multimedia. A Qt 5 build needs the Qt 5 multimedia libraries and plugins, including `qtmultimedia5-dev`, `libqt5multimedia5`, and `libqt5multimedia5-plugins`. A Qt 6 build needs the matching Qt 6 multimedia development and runtime packages.

If the app starts but audio is silent or the multimedia backend fails:

1. Check that the desktop audio service is running and that another application can play audio.
2. Run with `QT_DEBUG_PLUGINS=1` and look for failed multimedia or platform plugin loads.
3. Confirm that `qmake` and the runtime libraries come from the same Qt major version.
4. Try a fresh session and a clip that is known to contain audio; not every MLV file has an audio track.

## An MLV or MCRAW file will not import

- Use `File > Import MLV` and select files with `.mlv`, `.MLV`, `.mcraw`, or `.MCRAW` extensions.
- For a spanned recording, keep the main file and its `.m00`, `.m01`, and subsequent sidecars together and copy the complete set from the card.
- Check that the file is readable and that the copy from the camera card completed before deleting the card contents.
- Try opening one clip at a time. If the normal first read is too slow, `File > Fast Open and Import` can reduce first-read metadata work; it does not repair a corrupt or incomplete recording.
- If the app reports an MLV error, preserve the exact message and test a second known-good clip to distinguish a source-file problem from an installation problem.

## A saved session reports missing files

Sessions store clip paths and can use paths relative to the session file. Keep the session and media directory structure stable after saving. If media was moved, reopen the session and use the file-selection prompt to locate the missing source; save the session again after the paths are repaired.

Do not overwrite or delete the original session while recovering it. First make a copy of the session file and work from the copy.

## Playback is slow, black, or uses too much memory

High-resolution RAW playback is CPU- and memory-intensive. Try the following in order:

- Select a faster option under `Playback > Debayer for Playback`.
- Temporarily disable `Playback > AMaZE Cached` and close other memory-heavy applications.
- Use `Drop Frame Mode` for a realtime-oriented preview rather than requiring every frame to render.
- Reduce the viewer zoom and turn off scopes that are not needed.
- Restart the app after changing a cache-heavy workflow if memory use remains high.

The application derives a frame-cache limit from system RAM, but a high-resolution clip can still exhaust available memory during processing or export.

## Export fails or refuses the destination

- Export to a new directory with enough free space and avoid writing over the source media.
- If the app says it cannot safely replace the destination, choose a different filename instead of retrying the same path.
- Confirm FFmpeg is available when using an FFmpeg-backed codec. Audio-only and image/CinemaDNG paths have different requirements.
- Export a short cut range first. If the short export works, inspect the full-range source, disk space, and selected processing options.
- Keep the application open until the export-finished notification or completion dialog appears. An interrupted export may leave an incomplete file.

## Update checks fail or show an unexpected release

`Help > Check for Updates` currently queries the upstream GitHub releases API. It requires network access and is not a generic fork update service. A fork that publishes its own releases must change the updater endpoint, tag/version policy, and related hard-coded download endpoints before enabling this feature for users. See [Release checklist](RELEASING.md#fork-identity-versioning-and-update-channels).

## Linux AppImage focus-pixel-map installation

The AppImage is normally read-only. If you need to install a focus pixel map by drag and drop, extract it with the AppImage `--appimage-extract` option, keep `ffmpeg` and `raw2mlv` in the extracted `usr/bin` directory, and run the extracted `mlvapp` from that directory. This is an installation workaround, not a replacement for a normal packaged release.
