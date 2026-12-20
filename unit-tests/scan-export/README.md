# Scan export tests

These two programs are argument-driven fixtures built by `tools/scan-export/standalone/CMakeLists.txt`, independently of the repository Catch runner. The `test:donotrun` marker keeps the automatic Catch generator from adding a second main or running a fixture without its required paths. They have been executed as part of the scan release validation.

- `scan-export-tests NEW_OUTPUT_DIRECTORY`: real SDK software-device frames, known depth/color/motion, calibration, survey metadata, invalid/stale GNSS fixes, and USTAR output. Uses no physical hardware. A new output folder is required on each run.
- `scan-receiver-tests NEW_OUTPUT_DIRECTORY GNSS_SOURCE`: actual platform receiver path, used against a synthetic POSIX serial pseudo-terminal and local gpsd protocol server by the release validation driver.
- The independent Python package decoder validates metric geometry and every exported image/PLY/archive field against the synthetic fixture. See the released validation scripts/evidence.

The camera core is linked from the unchanged restored SDK. Live camera and physical GNSS receiver validation are separate from these tests.
