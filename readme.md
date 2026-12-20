# librealsense-community-L515

Community RealSense SDK and applications with restored L515/L500 support, other removed SDK 2 cameras, experimental SDK 1 drivers, and scan export tools. Based on upstream librealsense master SDK 2.59.2, with the applied restoration and scan changes retained. This is an independent community project.

## Download and install

Open [Actions](https://github.com/GregO1778/librealsense-community-L515/actions/workflows/community-release.yml) for per-commit build artifacts, or [Releases](https://github.com/GregO1778/librealsense-community-L515/releases) for reviewed installers. A successful build checks compilation and software tests; it does not establish hardware compatibility or measurement accuracy.

| Platform | Build outputs |
| --- | --- |
| Windows x64 | SDK/tools installer EXE, portable ZIP, React Viewer installer |
| Linux x64 (Ubuntu 22.04 baseline) | SDK/tools DEB and TAR.GZ, React Viewer DEB |
| Android arm64 + x86_64 | Camera APK, SDK AAR, supported native console tools ZIP |

Android signing is configured through four encrypted Actions secrets for trusted builds. Pull-request builds are unsigned and are not installable until signed. Fork maintainers must configure their own signing secrets. Tagged releases require a signed Android APK before a draft release is created. Windows installers are unsigned unless separately signed by the maintainer. [Build and release instructions](doc/COMMUNITY-BUILD.md) explain signing, dependencies and platform limits.

## Included work

- Restored L500/L515, SR300/SR305 and T265 code and historical SDK 2 tests.
- Experimental F200/R200/LR200/ZR300 SDK 1 drivers and explicit bridge on Windows/Linux.
- Native Viewer, Depth Quality, firmware updater, enumeration, terminal, DDS and scan utilities.
- Android USB recovery, packaged C++ runtime, and motion-enabled scan cleanup repair.
- Captured-frame and experimental combined-model views; optional post-scan local loop correction.
- Scan packages with calibration, raw/images/motion/GNSS metadata and ATLAScan exchange files.

The SDK 1 bridge and unavailable legacy cameras remain unverified with hardware. Android does not port the desktop GUI tools or the SDK 1 backend. The separate RealSenseID/host-recognition experiment is not part of this repository.

## Handheld scanning

[Android usage and deletion](doc/android-handheld-scan-1.5.md) explains Start/Stop, tracking feedback and saved scans. Combined models use experimental depth-only alignment anchored to the first accepted frame. Motion and GNSS are recorded without being fused into the trajectory. Actual processing speed depends on the device and selected streams. Moving-camera reliability and survey accuracy remain unvalidated; physical Android checks so far cover short D455 capture/start-stop cycles and saved views.

## Source provenance and privacy

Upstream base: `realsenseai/librealsense` commit `50d06ec64d2c9b3d857ba0a1cb9cd04a38ef2160`. Applied application baseline: `5ed39d116` (Scan 1.5). The public repository begins with a reviewed source snapshot, keeping local build/diagnostic history outside GitHub. Original source licensing, notices, tests and third-party material are retained. The upstream README is [preserved here](README.upstream.md).

Credentials, signing keys, local captures, personal face databases, caches and existing release archives are excluded. One public upstream `.bag` test fixture is retained with a pinned hash in the publication audit. [Contribution guidance](CONTRIBUTING.md) describes the checks.
