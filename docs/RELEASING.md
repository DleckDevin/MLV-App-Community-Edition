# Experimental snapshot checklist

This checklist is for an experimental, unmaintained fork-testing snapshot. Complete the fork-specific items before publishing any artifact, and repeat the warning that the artifact is not an upgrade, supported release, or maintained project.

## Fork identity, versioning, and update channels

- [x] Identify the build as **Mlvapp fork testing 404**, an experimental, unmaintained fork-testing snapshot of `ilia3101/MLV-App`.
- [ ] Update the visible product name and fork links consistently in `README.md`, `platform/qt/MainWindow.ui`, `platform/qt/MainWindow.cpp`, `platform/qt/mlvapp.desktop`, and macOS metadata as applicable.
- [x] Review hard-coded upstream endpoints. Update checks use the CE repository; focus-pixel-map downloads intentionally remain on the upstream repository and are documented as such.
- [ ] Set `VERSION_MAJOR`, `VERSION_MINOR`, `VERSION_PATCH`, and `VERSION_BUILD` in `platform/qt/MLVApp.pro`. The application display keeps its compatible major/minor form, while the updater identity includes the major/minor/patch release version and the qmake target version remains four-part.
- [x] Use `exp-vMAJOR.MINOR.PATCH` tags for experimental snapshots. Do not assume upstream `QTv...` tags identify a snapshot.
- [ ] Record the upstream baseline commit, fork commit, Qt major/minor version, compiler, bundled FFmpeg version, and bundled `raw2mlv` version in the release notes.
- [x] Do not reuse upstream release names, badges, or download links for modified binaries.

## Build and package

- [ ] Start from a clean checkout at the intended release commit. Confirm that no camera media, local Qt Creator files, or generated build output is included.
- [ ] Build the primary Qt target locally first. For the current automated Linux release path, use `.github/workflows/release-linux.yml`; the legacy platform workflows are manual-only.
- [ ] Confirm the package contains the external tools required by the advertised workflow: FFmpeg for video/audio export and `raw2mlv` for `Transcode and Import`.
- [ ] Confirm the GitHub Release contains exactly one complete Linux AppImage and one adjacent `.sha256` checksum; split terminal attachment parts are not release artifacts.
- [ ] On Linux, verify the AppImage includes the Qt multimedia plugins and that the extracted `usr/bin` layout still contains the tools. On Windows, verify Qt DLLs, MinGW/OpenSSL DLLs, `ffmpeg.exe`, and `raw2mlv.exe`. On macOS, verify the deployed `.app` contains the architecture-matched `ffmpeg` and `raw2mlv` binaries.
- [ ] Run `macdeployqt` for macOS bundles and test the `.app` before creating or distributing the DMG.
- [ ] If using the legacy helper in `osx_installer/`, update the hard-coded `v1.16` filename and volume label in `osx_installer/BuildInstaller.sh`, stage the deployed app under `osx_installer/app/`, and provide the expected `create-dmg-master` tool. Prefer the current macOS GitHub Actions workflows for normal releases.
- [ ] Generate checksums for every published archive and keep the exact build logs with the release record.

### Actions budget

- [x] Keep snapshot automation Linux-first and event-limited: `exp-v*` tags or explicit manual dispatch only.
- [x] Give manual test artifacts a three-day retention period.
- [ ] Do not add push or pull-request build triggers without an explicit budget decision.

## Functional smoke test

- [ ] Launch the packaged application on a clean or representative machine.
- [ ] Import a short known-good `.mlv` clip and, if available, a spanned clip or `.mcraw` clip.
- [ ] Scrub, play, use `Drop Frame Mode`, and confirm the expected audio behavior.
- [ ] Change a receipt, copy/paste it to another clip, save a session, close the app, and reopen the session.
- [ ] Test one representative FFmpeg video export, one still or CinemaDNG export if advertised, and a trimmed export. Do not export over the source media.
- [ ] If `Transcode and Import` is advertised, verify that it is visible and completes with the packaged `raw2mlv`.
- [ ] Check `Help > About...`, `Help > Check for Updates`, and any fork-specific support links. Confirm update checks do not send users to an unintended channel.
- [ ] Record known failures, platform limitations, and unavailable codecs in the release notes rather than implying universal support.

## Licensing and attribution

- [ ] Ship the repository's GPL license text from `LICENSE` with source distributions and preserve required license notices in binary distributions.
- [ ] Preserve the notices and license files for embedded components. At minimum review `src/mlv/OpenJPH/`, `src/mlv/mcraw/`, `platform/qt/avir/`, `platform/qt/maddy/`, and `src/librtprocess/`.
- [ ] Keep upstream copyright and author notices in modified files. Do not remove third-party notices when rebundling tools or libraries.
- [ ] Clearly state that the binary is a modified fork when changes are shipped, identify the source repository and upstream baseline, and provide the corresponding source for the distributed build as required by the applicable license terms.
- [ ] Document substantive fork changes in release notes and retain a copy of the exact source tree used to produce the binary.

## Release notes template

```text
Mlvapp fork testing 404 experimental snapshot <version>

Based on upstream commit: <commit>
Fork commit: <commit>
Platform / architecture: <platform>
Qt: <version and major version>
Compiler: <compiler and version>
FFmpeg: <version or bundled archive>
raw2mlv: <version or bundled archive>

Changes:
- <user-visible change>

Known limitations:
- <platform or codec limitation>

Support: <fork issue tracker or forum>
Source: <source repository and tag>
Checksums: <checksum file or values>
```
