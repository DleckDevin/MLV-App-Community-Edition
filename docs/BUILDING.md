# Building Mlvapp fork testing 404 experimental snapshot

The supported application is the Qt target in `platform/qt/MLVApp.pro`. It links the MLV and processing code directly from `src/` and uses Qt Core, GUI, Multimedia, Network, and Widgets. The project selects C++14 for Qt 5 and C++17 for Qt 6.

## Support matrix

| Target | Current repository baseline | Notes |
| --- | --- | --- |
| Linux | Qt 6 for experimental snapshot tags; Qt 5 remains in the legacy compatibility workflow | Local Qt 6 builds use `qmake6`. The tagged snapshot workflow creates the Qt6 AppImage. |
| Windows | Qt 5.15.2 with MinGW in CI | The workflow packages `MLVApp.exe`, FFmpeg, and `raw2mlv`. Qt 6 Windows packaging is not defined by the repository workflows. |
| macOS Intel | Qt 5 via Homebrew in CI | The project file expects Homebrew LLVM/OpenSSL paths for the Intel configuration. |
| macOS Apple Silicon | Qt 5 via Homebrew in CI | The project file expects `/opt/homebrew` LLVM paths for the arm64 configuration. Qt 6 may be easier to install, but it is not the current CI packaging baseline. |
| Cocoa | Legacy, very deprecated | `platform/cocoa/` is not the recommended application target and should not be used for new development. |

The source contains Qt 5/Qt 6 compatibility branches, but a successful compile does not guarantee identical multimedia plugins, packaging, or export behavior across distributions. Test the exact Qt major version and platform you plan to ship.

## Linux with Qt 6

These packages cover the qmake build on a current Debian-family system. Package names may differ on Fedora, Arch, or older distributions.

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends \
  build-essential g++ make qmake6 qt6-base-dev qt6-multimedia-dev \
  qt6-qpa-plugins uuid-dev libgomp1
```

Build outside the source tree's `platform/qt/` directory so generated files do not mix with inputs:

```sh
mkdir -p platform/build-qt6
cd platform/build-qt6
qmake6 ../qt/MLVApp.pro
make -j"$(nproc)"
./mlvapp
```

The direct build does not copy the bundled external tools into the build directory. For FFmpeg-backed exports, either make `ffmpeg` available on `PATH` or install the application as described below. The optional `Transcode and Import` action also requires `raw2mlv`.

### Install the Linux build and tools

The Linux `INSTALLS` rules in `MLVApp.pro` install the application and bundled tools under `$HOME/bin`, and the desktop file and icon under `$HOME/.local/share/`. From the build directory:

```sh
make install
export PATH="$HOME/bin:$PATH"
mlvapp
```

The install step extracts `ffmpeg` from `platform/qt/FFmpeg/ffmpegLinux.tar.xz` and `raw2mlv` from `platform/qt/raw2mlv/raw2mlvLinux.tar.xz`. If you use a different prefix or package the application yourself, keep the tool locations consistent with [Troubleshooting](TROUBLESHOOTING.md#ffmpeg-cannot-be-found).

### Legacy Linux with Qt 5

The legacy Linux workflow still provides a Qt5 compatibility build on Ubuntu 22.04. It is separate from the Qt6 tagged release workflow and installs the following components:

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends \
  make g++ qt5-qmake qtbase5-dev qtmultimedia5-dev \
  libqt5multimedia5 libqt5multimedia5-plugins libqt5opengl5-dev \
  libqt5designer5 libqt5svg5-dev libfuse2 libxkbcommon-x11-0 appstream
```

Add `uuid-dev` if your distribution reports a missing UUID header or linker dependency. Build with the Qt 5 qmake selected by your distribution:

```sh
mkdir -p platform/build-qt5
cd platform/build-qt5
qmake ../qt/MLVApp.pro
make -j"$(nproc)"
```

Qt 5 audio playback depends on the multimedia plugins being installed and discoverable. If the application launches but audio does not, inspect the plugin diagnostics described in [Troubleshooting](TROUBLESHOOTING.md#linux-audio-or-qt-plugin-failures).

## Windows

The repository's Windows workflow uses Qt 5.15.2 with the MinGW 8.1 64-bit kit:

1. Install Qt 5.15.2 with the matching MinGW kit, plus `make` and the MinGW runtime.
2. Open `platform/qt/MLVApp.pro` in Qt Creator, select the kit, and build; or follow the workflow's qmake shape from a Windows shell:

   ```bat
   mkdir platform\build
   cd platform\build
   C:\Qt\5.15.2\mingw81_64\bin\qmake.exe -r ..\qt\MLVApp.pro
   make.exe
   ```

3. Run `windeployqt` against the resulting `MLVApp.exe` and keep the MinGW OpenMP runtime and OpenSSL DLLs beside it.
4. Extract `platform/qt/FFmpeg/ffmpegWin64.zip` and `platform/qt/raw2mlv/raw2mlvWin64.zip` into the same release directory. The 32-bit archives are separate and are not used by the current CI workflow.

The Windows workflow in `.github/workflows/Windows.yml` is the authoritative packaging reference. It does not define a Qt 6 Windows release.

## macOS

The CI workflows install Qt 5, LLVM, and OpenSSL with Homebrew, then run `qmake`, `make`, and `macdeployqt`:

```sh
brew install llvm qt5 openssl
mkdir -p platform/build
cd platform/build
/opt/homebrew/opt/qt@5/bin/qmake -r ../qt/MLVApp.pro
make -j8
/opt/homebrew/opt/qt@5/bin/macdeployqt "Mlvapp fork testing 404.app" -dmg
```

Use `/usr/local/opt/qt@5/bin/` on Intel Homebrew installations. The `.pro` file also selects LLVM and OpenSSL from `/opt/homebrew/opt/` for arm64 and `/usr/local/opt/` for x86_64. If your Homebrew prefix differs, configure a matching Qt Creator kit or adjust the local build configuration; do not assume the hard-coded paths will work unchanged.

The qmake post-link rules unpack the architecture-specific FFmpeg and `raw2mlv` archives into the application bundle. Any resulting `.app` or `.dmg` is an experimental, unmaintained snapshot and must not be treated as a supported upgrade. The legacy Cocoa target is not a substitute for this Qt build.

## CI and packaging references

The repository has four GitHub Actions workflows:

- `.github/workflows/release-linux.yml` builds the Qt6 experimental snapshot, runs packaged smoke checks, and publishes one complete AppImage plus its `.sha256` checksum.
- `.github/workflows/Linux.yml` is the legacy Qt5 compatibility build and creates an AppImage with Linux multimedia plugins, FFmpeg, and `raw2mlv`.
- `.github/workflows/Windows.yml` builds with Qt 5.15.2 MinGW, deploys Qt, and packages the Windows tools.
- `.github/workflows/macOS-Intel.yml` and `.github/workflows/macOS-Arm64.yml` build Qt 5 apps and create DMG files with `macdeployqt`.

The legacy platform workflows run for pull requests to `master` and can be run manually. The Qt6 snapshot workflow runs for `exp-v*` tags or an explicit manual dispatch. These workflows create experimental artifacts rather than supported releases.
