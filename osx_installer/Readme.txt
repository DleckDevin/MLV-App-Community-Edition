Steps to pack the image:

- Run Qt's deployment tool on the release bundle:
  `<path to qt>/bin/macdeployqt <path to snapshot>/Mlvapp\ fork\ testing\ 404.app`
- Set the release version once, for example: `VERSION=1.16.0`.
- Sign the deployed app with the project's release identity and notarize it before publishing.
- Copy `Mlvapp fork testing 404.app` to `osx_installer/app/` (or set `MLVAPP_APP_DIR` to another bundle path).
- Build the DMG from any working directory:
  `MLVAPP_VERSION="$VERSION" MLVAPP_ARCH=arm64 ./osx_installer/BuildInstaller.sh`

`BuildInstaller.sh` resolves its own resources, validates `Info.plist`, the main executable,
`MLVAPP.icns` (or the legacy `MLV App.icns`), and the bundled `ffmpeg` and `raw2mlv`
helpers, then writes `Mlvapp-fork-testing-404.<version>.OSX.dmg` in the current directory when no architecture is selected. With `MLVAPP_ARCH`, it writes the architecture-qualified `Mlvapp-fork-testing-404-<version>-macos-<arch>.dmg`. Set
`MLVAPP_ARCH=x86_64` for an Intel bundle. The architecture check requires macOS `lipo`.
Set `MLVAPP_REQUIRE_HELPERS=0` only for the legacy Cocoa bundle, which does not include
those Qt helper binaries.

The repository does not vendor `create-dmg`; provide an executable at
`osx_installer/create-dmg-master/create-dmg` or set `MLVAPP_CREATE_DMG` explicitly.
