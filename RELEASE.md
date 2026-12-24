# Mlvapp fork testing 404 experimental snapshot guide

This repository publishes an **experimental, unmaintained fork-testing snapshot** of [MLV App](https://github.com/ilia3101/MLV-App). It contains local fixes and experiments that may be incomplete, unreviewed, or non-maintainable. It is not an upgrade, supported release, or maintained project. Do not use it for production or present its binaries as official upstream releases.

## Product identity

- **Working name:** Mlvapp fork testing 404.
- **Compatibility:** Keep the `MLV App` settings namespace, receipt format, and file associations during the compatibility phase. A later branding release can update the visible name, bundle identifiers, and update endpoint together.
- **Update ownership:** The updater points at `DleckDevin/Mlvapp-fork-testing-404` experimental snapshot releases. Focus-pixel-map downloads remain upstream by design.

## Versioning

Use semantic versions in the form `MAJOR.MINOR.PATCH`:

- Increment `MAJOR` for incompatible receipt, session, or command-line changes.
- Increment `MINOR` for backwards-compatible features and UI changes.
- Increment `PATCH` for fixes, packaging updates, and security hardening.
- Keep `VERSION_BUILD` for CI/build provenance only; do not use it as the public release identity.
- Tag experimental snapshots as `exp-vMAJOR.MINOR.PATCH`; tag preview snapshots as `exp-vMAJOR.MINOR.PATCH-beta.N` or `exp-vMAJOR.MINOR.PATCH-rc.N`.

The qmake version remains the source of truth in `platform/qt/MLVApp.pro`. Every release tag, desktop artifact, macOS bundle, and About dialog must resolve to the same public version.

## Release channels

1. **Experimental snapshot:** disposable artifacts for inspection; no support or maintenance promise.
2. **Preview snapshot:** opt-in testing artifacts; publish manually with the experimental warning.
3. **Nightly:** CI artifacts for contributors; no automatic update and no compatibility promise.

The updater should ignore draft and prerelease GitHub releases for the Stable channel. A future channel selector can opt into Beta without changing the stable feed.

## Current automation

The conservative GitHub Actions policy is intentional:

- `.github/workflows/release-linux.yml` runs only for `exp-v*` tags or an explicit `workflow_dispatch` request.
- Tagged Linux Qt6 builds publish an AppImage and SHA-256 checksum to a GitHub Release.
- Manual Linux builds upload a short-retention artifact for testing and do not create a release.
- Pull requests and ordinary pushes do not start release builds.
- Windows and macOS workflows remain manual until their packaging paths are explicitly reviewed and requested.

Do not add push or pull-request triggers merely to get automatic validation; that spends the repository's Actions allowance. Prefer local builds and focused tests, then use a manual workflow run for a release candidate.

## Packaging plan

The existing CI targets remain the baseline for future platform work:

- Linux: AppImage containing the Qt runtime and the supported `ffmpeg`/`raw2mlv` helpers.
- Windows: a zipped `MLVApp` directory produced after `windeployqt`, including required runtime DLLs and helper binaries.
- macOS Intel and Apple silicon: separately built, deployed `.app` bundles and DMGs; sign and notarize outside the unsigned development workflow.

Recommended artifact names are `Mlvapp-fork-testing-404-<version>-linux-x86_64.AppImage`, `Mlvapp-fork-testing-404-<version>-windows-x86_64.zip`, `Mlvapp-fork-testing-404-<version>-macos-x86_64.dmg`, and `Mlvapp-fork-testing-404-<version>-macos-arm64.dmg`. The macOS helper script accepts `MLVAPP_VERSION` so the DMG name and volume label do not drift from qmake.

Before publishing a tagged Linux release:

1. Build locally from the intended source tree and run the focused regression and Qt tests.
2. Confirm the About dialog, desktop metadata, and artifact filename agree on the version.
3. Run a smoke test with synthetic or disposable test inputs; do not use irreplaceable footage.
4. Verify that update checks use the experimental snapshot endpoint and show a useful failure message while offline.
5. Push an `exp-vMAJOR.MINOR.PATCH` tag and let the Linux snapshot workflow attach the AppImage and checksum.
6. Add release notes covering the upstream baseline, fork commit, known limitations, and tested export paths.

## GPL and attribution requirements

- Ship the top-level GPL license with every binary package.
- Publish the exact corresponding source tree, including build scripts and local modifications, for every distributed binary version.
- Include `THIRD_PARTY_NOTICES.md` and the license text or a clear license location for every bundled component and asset.
- Preserve upstream copyright and license notices in source files and in the About/credits surface.
- For Qt deployments, include the applicable Qt LGPL/GPL notice and comply with the selected Qt distribution terms.
- For bundled FFmpeg and `raw2mlv` binaries, include the exact build/license notices and source offer required by the selected builds before publishing installers.
- Do not describe the fork as an official Magic Lantern or upstream MLV App release.
