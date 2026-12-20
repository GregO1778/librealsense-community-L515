# Restored L500 tests

This isolated suite restores the files removed or changed by a34f83a88302c8ab6e64901f14f51b7436abc76a from its parent e5495124859c559dd41f6df3369ae8242c868ddf. The manifest records original and adapted hashes. Shared L500 cases are extracted into separate tests; historical monolithic sources are retained as reference rather than replacing current master tests.

Build with BUILD_UNIT_TESTS=ON and UNIT_TESTS_ARGS="-r l500-legacy --context restoration-build". Use BUILD_SHARED_LIBS=OFF to compile the static-only tests. On Windows, use a short source/build path. The restoration-build context permits compilation of three historically disabled tests; it does not establish that their previous failures have been fixed. Normal execution keeps them disabled.

Camera-free cases are under algo/thermal-loop and rsutils/time. Live cases require an L515, and some perform hardware reset, calibration or preset changes. Select cases deliberately; do not run every executable blindly. The historical firmware-write Python test requires --allow-firmware-update. Compatibility tests require --fw-data and do not write firmware.

List Python tests with `python run-python-suite.py --list`. Execute selected tests with `python run-python-suite.py --sdk-dir PATH --regex PATTERN`. PATH must contain the patched pyrealsense2 extension, its SDK library, and pyrsutils for firmware tests. No L500 device returns skip code 77. The original donor revisions and Windows/Pi reliability results differ from this master build; restored historical tests are not automatically hardware validated.
