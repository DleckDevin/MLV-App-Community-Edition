# Developer onboarding

## Before changing code

Clone the repository and make a branch from the revision you intend to modify. Do not add camera media, generated build directories, Qt Creator user files, or private export results to a change. The repository has no tracked MLV sample fixture and no standalone automated test suite.

```sh
git clone https://github.com/ilia3101/MLV-App.git
cd MLV-App
git switch -c my-change
```

If you are working in a downstream fork, replace the clone URL and record the upstream commit used as your baseline in the pull request or release notes.

## Repository map

- `platform/qt/MLVApp.pro` — qmake target, Qt modules, compiler flags, version values, bundled-tool packaging, and install rules.
- `platform/qt/MainWindow.cpp` and `platform/qt/MainWindow.ui` — primary application window, menus, import/session/export actions, and platform integration.
- `platform/qt/ExportSettingsDialog.*` — export settings and presets.
- `platform/qt/SessionModel.*` and `platform/qt/ReceiptSettings.*` — session and per-clip adjustment state.
- `src/mlv/` — file parsing, frame/audio access, caching, and RAW-level operations.
- `src/processing/` — image processing and color operations.
- `platform/qt/help/` — the HTML help content bundled into the Qt application.
- `.github/workflows/` — current build and packaging workflows.

## Build a clean local tree

Use an out-of-source build directory. This keeps qmake output, object files, and generated UI code out of the source folders:

```sh
mkdir -p platform/build-dev
cd platform/build-dev
qmake6 ../qt/MLVApp.pro
make -j"$(nproc)"
```

Use `qmake` instead of `qmake6` when intentionally testing the Qt 5 baseline. Record the output of `qmake -v` or `qmake6 -v` in bug reports. See [Building MLV App](BUILDING.md) for platform-specific dependencies and packaging.

The project currently defines `STDOUT_SILENT`, so normal builds suppress some library diagnostics. For a local diagnostic build, remove that define only in the local checkout or use a debugger; do not silently change release behavior in an unrelated patch.

## Smoke-test workflow

There are no unit or integration test commands wired into the GitHub workflows. The standalone `platform/binning_test/` directory is an old low-level helper, not a complete application regression suite. Every functional change should receive a focused manual smoke test using a short, disposable clip:

1. Launch the exact binary produced by the build.
2. Create a new session and import one known-good `.mlv` or `.mcraw` file.
3. Verify the changed path with a small frame range before running a full export.
4. Save and reopen a session if the change affects sessions, receipts, or paths.
5. Test the relevant platform-specific tool path (`ffmpeg`, `raw2mlv`, Qt multimedia plugins, or macOS AVFoundation).
6. Remove generated media and build artifacts from the change before reviewing the diff.

Keep fixtures safe:

- Use a short copy of footage, never the only copy from a camera card.
- Keep spanned sidecars together; do not rename or edit camera files to create a test.
- Export to a fresh temporary directory outside the repository and never test overwrite behavior against the source clip.
- Do not commit `.mlv`, `.m00`, `.m01`, `.mcraw`, large rendered files, or private metadata.
- Existing files under `pixel_maps/` and `receipts/` are repository data, not a complete regression fixture set. Use them only for the specific feature they exercise.

## Debugging

Run the application from a terminal to capture loader and runtime messages:

```sh
QT_DEBUG_PLUGINS=1 ./mlvapp 2>qt-plugins.log
```

For a native crash, start the exact binary under GDB:

```sh
gdb --args ./mlvapp
```

At the `(gdb)` prompt, use `run`, then `bt` after the crash. If the crash requires a particular clip, open it through the UI first or pass a path only if the platform build supports the file-opening behavior being tested. The Qt `main.cpp` path accepts a first argument for `.mlv`, `.masxml`, `.command`, and `.fpm` files; this is a convenience for debugging, not a stable command-line interface.

For export failures, preserve the first error dialog, the selected codec and option, whether audio was enabled, the cut range, and the FFmpeg version. Do not infer that an FFmpeg error is a decoder error without checking the source clip and the command path.

## Code and documentation changes

Keep changes small and focused. When a UI action, file path, build command, or release behavior changes, update the relevant guide in the same change. Use the labels shown in `platform/qt/MainWindow.ui` and the actual paths in `platform/qt/MLVApp.pro`; do not document a menu item or script that the current source does not expose.

Before opening a pull request:

```sh
git diff --check
git status --short
```

Review generated files and media separately from source changes. The GitHub Actions workflows build pull requests but do not replace manual media/export smoke testing.
