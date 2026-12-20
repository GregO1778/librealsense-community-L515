# Community builds and installers

The Community builds and installers workflow runs on pushes to main, pull requests, version tags and manual dispatch. It builds the patched SDK/apps, not operating-system images. All actions are pinned to commits; Dependabot proposes action updates. Manual dispatch can select all platforms, Windows, Linux or Android; pushes and tags always select all platforms.

Windows uses the hosted Windows 2022 / Visual Studio 2022 image and Inno Setup. Linux targets Ubuntu 22.04 x64 with the RSUSB backend, a DEB package and a portable TAR.GZ. Desktop builds include DDS, the experimental SDK 1 bridge and the restored SDK 2 camera code. The REST/React backend freezes against this repository's built Python bindings, rather than installing stock pyrealsense2 from PyPI. React packaging produces Windows NSIS and Linux DEB installers.

Android uses JDK 17, Gradle 8.11.1, NDK 28.0.13004108, API 35/build-tools 35.0.0, with API 24 minimum. It builds arm64-v8a and x86_64 native libraries, the scan JNI extension, matching libc++_shared.so, the Camera app, AAR and supported console tools. Native console tools need suitable Android USB permission/runtime setup; the app implements Android permission handling. SDK 1 and desktop graphical executables are not Android ports.

## One-time Android signing setup

In Settings > Secrets and variables > Actions, configure all four repository secrets:

- ANDROID_KEYSTORE_BASE64: base64 of the chosen private keystore.
- ANDROID_KEYSTORE_PASSWORD: keystore password.
- ANDROID_KEY_ALIAS: signing alias.
- ANDROID_KEY_PASSWORD: key password.

Keep keystores outside the source tree. The workflow decodes the key into the runner's temporary build folder, passes passwords through environment variables and deletes the decoded file after signing. These secrets are withheld from pull-request builds. No key is included in artifacts. To update an existing installed app without removing its saved scans, use the same signing key as that app; changing certificates requires a separate migration. The maintainer can configure the existing signing key as encrypted Actions secrets to preserve in-place updates; the key is never committed.

Without these secrets, CI produces an explicitly named unsigned APK and AAR for verification. A version tag cannot create a release draft unless Android signing succeeds. Windows installer Authenticode signing is not configured; the included Microsoft runtime redistributable is downloaded from Microsoft's distribution endpoint.

## Release a version

Run the workflow manually to validate all platforms. Then tag the reviewed commit with a semantic version such as v2.59.2-scan.1.5 and push the tag. After all platform jobs pass, the workflow gathers packages, computes SHA256SUMS.txt and creates a draft GitHub Release. Review it and publish it from Releases. No workflow automatically changes camera firmware or runs hardware tests.

Local entry points: scripts/release/build_desktop.py, build_react.py and build_android.py. Each accepts --build-dir and --output-dir; desktop and Android also accept --version. Supply dependencies equivalent to the workflow. Repository defaults use build directories you explicitly choose; keep local builds on the project drive. Original releases and patch archives remain in the local workspace, outside this public Git history.
