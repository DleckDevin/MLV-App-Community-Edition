Steps to pack the image:
- <path to qt>/bin/macdeployqt <path to MLVApp release>/MLV\ App.app
- VERSION=1.16.0
- MLVAPP_VERSION="$VERSION" sudo codesign --force --deep --sign - <path to MLVApp release>/MLV\ App.app/Contents/MacOS/MLV\ App
- copy "MLV App.app" to app folder
- MLVAPP_VERSION="$VERSION" ./BuildInstaller.sh

The installer script writes `MLVAppCE.<version>.OSX.dmg`. Replace the ad-hoc identity signing command with the project's release signing and notarization process before publishing.
