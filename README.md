# Mlvapp fork testing 404

[![Experimental snapshot](https://img.shields.io/github/v/release/DleckDevin/Mlvapp-fork-testing-404?display_name=tag&sort=semver&label=experimental%20snapshot)](https://github.com/DleckDevin/Mlvapp-fork-testing-404/releases)
[![License: GPLv3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)
[![Based on MLV App](https://img.shields.io/badge/based%20on-MLV%20App-6f42c1)](https://github.com/ilia3101/MLV-App)

[![Download experimental Linux snapshot](https://img.shields.io/badge/Download-experimental%20Linux%20snapshot-2ea44f?logo=linux&logoColor=white)](https://github.com/DleckDevin/Mlvapp-fork-testing-404/releases/latest)

**Mlvapp fork testing 404** is an experimental, unmaintained fork-testing snapshot of [MLV App](https://github.com/ilia3101/MLV-App) for inspecting local fixes against Magic Lantern MLV and MCRAW workflows. It is not a maintained project and does not represent an upgrade to MLV App.

> **EXPERIMENTAL / UNMAINTAINED:** This snapshot contains local fixes and experiments that may be incomplete, unreviewed, or non-maintainable. Do not trust it for production, irreplaceable footage, or ongoing project work. Do not treat it as an upgrade, supported release, or maintained replacement for upstream MLV App. It is not affiliated with Magic Lantern or the upstream maintainer.

The application itself continues to use the compatible `MLV App` settings and file formats. Processing behavior around focus-pixel maps, dead/bad-pixel correction, stripes, Dual ISO, demosaic, and intentional exposure handling is preserved unless a release note explicitly says otherwise. See [release notes and policy](RELEASE.md) and [third-party notices](THIRD_PARTY_NOTICES.md) before redistributing a build.

## Start here

- **Inspecting an artifact:** download the experimental Linux AppImage and its adjacent `.sha256` file from [experimental artifacts](https://github.com/DleckDevin/Mlvapp-fork-testing-404/releases). Use disposable copies only. No extraction or terminal reassembly is required.
- **Building from source:** follow [Building MLV App](docs/BUILDING.md). The normal build is the Qt application in `platform/qt/`; the Cocoa application is legacy and not recommended.
- **Using the application:** follow the workflow below, then see [Troubleshooting](docs/TROUBLESHOOTING.md) for common failures.
- **Contributing:** read [Developer onboarding](docs/DEVELOPING.md) before changing code or preparing a pull request.
- **Inspecting packaging:** read the [experimental snapshot checklist](docs/RELEASING.md).
- **Tracking experimental work:** use the [roadmap](docs/ROADMAP.md) and [issue tracker](https://github.com/DleckDevin/Mlvapp-fork-testing-404/issues).

## Quick start

### 1. Launch

The executable name depends on the platform:

| Platform | Qt build output | Typical packaged entry point |
| --- | --- | --- |
| Linux | `mlvapp` | The complete Qt6 AppImage, or `mlvapp` from a local build |
| Windows | `MLVApp.exe` | `MLVApp.exe` |
| macOS | `Mlvapp fork testing 404.app` | `Mlvapp fork testing 404.app` |

For an experimental Linux artifact, run `chmod +x Mlvapp-fork-testing-404-*-linux-x86_64.AppImage` once if you choose to inspect it. Its Qt runtime, FFmpeg, and `raw2mlv` are bundled. FFmpeg is required for most video exports, and `raw2mlv` is required for the optional RAW-image transcode workflow.

### 2. Import footage

1. Start a session with `File > New Session`, or use the current session.
2. Choose `File > Import MLV`.
3. Select one or more `.mlv` or `.mcraw` files. Keep any spanned-clip sidecar files in the same directory as the main clip.
4. Select a clip in the session list to make it active. Use `File > Clip Information` to inspect the source metadata.

For a clip already referenced by an FCPXML project, use `File > FCPXML Import Assistant` or `File > FCPXML Selection Assistant`. The optional `File > Transcode and Import` action is only shown when a usable `raw2mlv` executable is available.

### 3. Edit and preview

- Show the controls with `View > Show Edit Area`.
- Adjust RAW correction, white balance, exposure, processing profile, curves, LUTs, denoising, and other available controls for the active clip.
- Use `Edit > Copy Receipt` and `Edit > Paste Receipt` to reuse adjustments. `Edit > Reset Receipt` restores the active clip's receipt; `Edit > Use Default Receipt` applies the default.
- Use `Playback > Play`, `Next Frame`, `Previous Frame`, `Loop`, and `Drop Frame Mode` to review the clip. The timeline slider can be used to jump to a frame.
- Choose a faster debayer under `Playback > Debayer for Playback` when interactive playback is slow. The `AMaZE Cached` option trades memory and cache time for smoother high-quality playback.
- Enable scopes and overlays from `View`, including `Show Histogram`, `Show Waveform Monitor`, `Show Parade`, `Show Vector Scope`, and `Show Zebras`.

### 4. Export

1. Select one or more clips in the session list.
2. Choose `File > Export Settings` and select the codec, option, debayer mode, resize, frame-rate override, audio, and other available settings.
3. Choose `File > Export Selected Clips`, select a new destination, and wait for the export to finish.
4. For a still image, choose `File > Export Current Frame` instead.

Export settings are platform-dependent. FFmpeg-backed exports use the `ffmpeg` executable described in [Building MLV App](docs/BUILDING.md); macOS can also expose the AVFoundation export path. Exporting never replaces a file silently. If the destination cannot be safely replaced, choose a different output path.


### 5. Scripting and automation

Post-export scripts are `.command` files stored beside the application executable. The GUI preserves a valid selection when scripts are rescanned and launches scripts from the script directory. Existing scripts can continue to read compatibility context files in `/tmp/mlvapp_path`.

For isolated or headless automation, the executable provides a scripting-only command path without constructing the main window:

```text
mlvapp --list-scripts [--script-dir DIRECTORY] [--json]
mlvapp --install-script FILE [--script-dir DIRECTORY] [--json]
mlvapp --run-script NAME [--script-dir DIRECTORY] [--context-dir DIRECTORY]
       [--output-dir DIRECTORY] [--mlv FILE ...]
       [--tiff-fps FPS --tiff-folder DIRECTORY] [--json]
```

`--run-script` launches a post-export script; it does not decode or export MLV files. A successful launch means the detached shell process started, not that the script later completed successfully. Use a unique `--context-dir` for concurrent jobs; it is also exported as `MLVAPP_SCRIPT_CONTEXT`. Invalid script names and indexes return deterministic errors, and context files are written atomically.

### 6. Save work

- Use `File > Save Session` or `File > Save Session as...` to save the session metadata and clip references.
- Keep the session file and source media in a stable layout. Sessions store clip paths and may need relinking if the media is moved.
- Use `File > Save Session Metadata` when a CSV summary is useful.
- Use `Edit > Export Receipt` to save adjustments as a `.marxml` receipt and `Edit > Import Receipt` to load one later.

## Experimental artifacts

### Mlvapp fork testing 404 v1.16.0 snapshot

- **Downloads:** [experimental artifacts](https://github.com/DleckDevin/Mlvapp-fork-testing-404/releases) — snapshots may contain a complete Qt6 x86-64 AppImage and checksum for disposable testing.
- **Issues:** use the [experimental issue tracker](https://github.com/DleckDevin/Mlvapp-fork-testing-404/issues) for findings and the [roadmap](docs/ROADMAP.md) for planned experiments.
- **Documentation:** [in-app user manual](platform/qt/help/help.htm), [build guide](docs/BUILDING.md), and [troubleshooting](docs/TROUBLESHOOTING.md).
- **Automation policy:** tagged `exp-v*` builds publish experimental snapshots; manual builds create short-retention artifacts; pull requests and ordinary pushes do not consume build minutes.

## Changelog

### Mlvapp fork testing 404 v1.16.0 experimental snapshot

#### Reliability and validation

- Added stronger bounds checks for MLV frame indexes, chunk references, frame dimensions, metadata offsets, and metadata block sizes.
- Added regression coverage for malformed and out-of-range MLV container data.
- Kept the normal regression suite, sanitizer suite, playback tests, export-settings tests, external-tool tests, and Qt6 build green.

#### Processing and resource handling

- Hardened resource ownership and failure cleanup in threaded blur, filters, GenAnn, spline interpolation, and Sobel processing.
- Preserved focus-pixel maps, dead and bad-pixel correction, stripes, Dual ISO, demosaic processing, and intentional exposure handling.

#### Manual and scripting support

- Hardened Markdown manual rendering with escaping, URL validation, parser limits, and safer HTML handling.
- Improved external-tool validation, launch failure reporting, and transcode orchestration.

#### Packaging and releases

- Improved macOS bundle metadata and installer version handling.
- Added a Qt6 Linux release workflow with packaged smoke checks.
- Changed Linux releases to publish one complete x86-64 AppImage plus one SHA-256 checksum instead of split terminal attachment parts.
- Added fork identity, build, troubleshooting, and experimental snapshot documentation.

### Upstream MLV App

- [Upstream releases](https://github.com/ilia3101/MLV-App/releases) and [MLV App](https://mlv.app)
- [Upstream wiki](https://github.com/ilia3101/MLV-App/wiki)
- [Upstream issue tracker](https://github.com/ilia3101/MLV-App/issues)
- [Magic Lantern forum thread](https://www.magiclantern.fm/forum/index.php?topic=20025.0)

Do not assume this snapshot and upstream binaries are interchangeable. The experimental updater checks the fork-testing snapshot feed, while focus-pixel-map data remains sourced from the upstream repository for compatibility and provenance.

## Project capabilities

The Qt application currently includes:

- MLV, spanned MLV, and MCRAW import, sessions, receipts, MAPP files, FCPXML assistants, and clip metadata inspection.
- RAW correction, dual-ISO handling, dark-frame subtraction, focus and bad-pixel tools, debayer selection, LUTs, profiles, curves, denoising, and color controls.
- Frame-by-frame and drop-frame playback, audio playback, loop playback, timeline navigation, zoom, histogram, waveform, RGB parade, vectorscope, and zebras.
- FFmpeg-backed video, audio, and image-sequence exports, plus CinemaDNG, MLV, and macOS AVFoundation export paths where the platform build enables them.

The exact options depend on the platform build and the bundled external tools. This README intentionally avoids promising a codec or packaging mode that may not be present in every build.

## Repository map

- `platform/qt/` — primary Qt application, UI files, bundled tools, help, and packaging assets.
- `src/mlv/` — MLV/MCRAW parsing, frame access, audio, caching, and RAW support.
- `src/processing/` — image processing, profiles, filters, LUTs, and denoising.
- `platform/cocoa/` — legacy Cocoa application; use the Qt target for new work.
- `.github/workflows/` — current Linux, Windows, and macOS build workflows.
- `pixel_maps/` and `receipts/` — repository data files; do not treat them as a complete media test suite.

## License and attribution

The repository includes the GNU General Public License, version 3, in `LICENSE`. It also contains components with their own notices and license files, including code under `src/mlv/OpenJPH/`, `src/mlv/mcraw/`, `platform/qt/avir/`, `platform/qt/maddy/`, and `src/librtprocess/`. Preserve those notices when redistributing source or binaries. See [Licensing and attribution](docs/RELEASING.md#licensing-and-attribution) before shipping a fork.
