# Experimental SDK1 restoration

This directory restores the SDK1 v1.12.4 driver implementation for F200,
R200, LR200 and ZR300 in a separate `realsense-sdk1-legacy` library. It
does not replace any SDK2 drivers or change SDK2 public API definitions.
Enable it in the main build with `-DBUILD_LEGACY_SDK1=ON` (default OFF).
The library also builds independently with CMake on Windows and Linux.

The source donor is tag v1.12.4, commit
`24ddaecfc6e1099f96330757181174e7054d6cd6`. Historical source, public headers,
and offline/live tests are retained. New build definitions replace the
obsolete SDK1 build configuration inside this isolated directory only.

Changes to the donor implementation:

* SDK1 enumeration accepts only Intel F200, R200, LR200 and ZR300. SR300
  remains available through the restored SDK2 implementation.
* Context reference counting is updated only after successful construction.
* A missing Linux `/sys/class/video4linux` directory returns an empty device
  list; other access errors remain errors.
* Explicit standard-library includes support current compilers.

`rs-sdk1-bridge` lists SDK1 cameras. `rs-sdk1-bridge --depth-smoke` starts the
first legacy camera at its historical best-quality depth preset, copies
60 Z16 frames into an SDK2 software sensor, and checks SDK2 point-cloud
processing. Exit code 4 means no legacy camera was connected, not a pass.
The bridge preserves calibrated intrinsics and depth scale. This is an
explicit experimental depth bridge, not automatic SDK2 discovery.

Limitations: current RealSense Viewer and ordinary SDK2 context enumeration
do not automatically use this library. Color/IR/fisheye and ZR300 motion
remain accessible through the isolated SDK1 API but are not forwarded by
the depth bridge. Legacy camera hardware has not been tested. Linux uses
the historical V4L2 backend and may need the SDK1 kernel format patches
for camera-specific formats. Android/macOS are not supported by this new
build. Do not open the same physical camera from SDK1 and SDK2 concurrently.

Tests: `SDK1_BUILD_TESTS=ON` builds the historical 40-case offline suite and
a device isolation check. Run `ctest --test-dir BUILD -C Release
--output-on-failure`. Historical live tests are retained as source and
require their corresponding camera; they are not run as offline tests.
