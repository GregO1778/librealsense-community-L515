Optional combined-model and captured-frame viewing is documented in [scan-reconstruction.md](scan-reconstruction.md). The descriptions below refer to original per-frame measurements; the derived model is an additional, separately labeled output.

# RealSense SDK 2.59.2 â€” Scan Export 1.0.0

This extends the restored original **RealSense Viewer**, Android **RealSense Camera** app and SDK tools. It is independent of the Host Face Lab experiment. Existing SDK and Host Face Lab releases are preserved.

The new scanner records a sequence of camera-local point clouds with calibration, native images, motion observations and optional GNSS. Each export is an ordinary archive containing readable PLY and JSON files. It does not merge moving frames into a registered model or claim surveyed positions from an accelerometer/gyro.

## Downloads and quick start

**Windows x64:** install the Scan SDK installer or extract the matching portable ZIP to a writable G: folder. Launch `RealSense.Viewer.exe`. Existing camera tools and restored camera SDK libraries are included. No firmware or driver update is performed by this release.

**Linux x64:** extract the SDK TAR.GZ, then run `RealSense-SDK/bin/realsense-viewer`. Built on Ubuntu 22.04 / glibc 2.35. Standard graphics/USB dependencies and device permissions are still needed. This package also corrects a baseline Linux Viewer/depth-tool startup logging relocation fault without changing the camera SDK libraries. The package includes the prior SDK's USB rules; do not install rules blindly over custom rules. This is not a Raspberry Pi ARM64 binary.

**Android:** install `RealSense-Camera-2.59.2-Scan-1.0.0-Android-arm64-x64.apk` on Android 7.0+ (arm64-v8a or x86_64). It keeps the original application ID, `com.intel.realsense.camera`, with version code 7 / version name `2.59.2-scan.1`. It is signed with the existing project development certificate. It can update the previous matching signed custom Camera app; the separate Host Face Lab app is unaffected. Export existing recordings before replacing/uninstalling applications. The matching AAR includes the new `ScanSession` Java/native API. The GNSS USB UI and serial drivers are in the Camera app rather than the AAR.

## Desktop Viewer

1. Connect the camera and enable its required streams. Enable Depth and Color for colored clouds, Infrared for intensity when supported, and the motion streams you want to retain. Existing camera capability and bandwidth constraints still apply.
2. Switch to 3D and open **Export â†’ Scan package**. The original PLY export remains available in its own tab.
3. Enter an optional project name, required accuracy in meters, target coordinate system and vertical datum. Leave unknown settings empty (accuracy 0 means unspecified). A control/settings file can provide control coordinates, known distances and rig information; see `project-settings.example.json` and `FORMAT.md`.
4. Select position source **Off**, **Built-in location**, or **USB GNSS receiver**. For USB, enter its serial port and baud rate. Default is GNSS off.
5. Set the video snapshot rate (default 1/second, allowed 0.1â€“10), select **Start scan**, and choose a new `.rscan.tar` file. Actual data is written incrementally into a new adjacent `.rscan.tar.files` folder.
6. Reopen **Export â†’ Scan package** and choose **Stop and write archive**. Keep the app open until it reports `Saved ...`. Reopening the dialog lets you check saved/dropped-record counts and GNSS status. The Export control remains accessible for stopping a scan even if depth streaming has stopped.

The archive and its data folder are both retained. Do not remove a recording folder during acquisition. If the app is interrupted, the folder may contain recoverable partial data; its manifest status and errors describe completion. Normal app exit stops and retains the folder but does not replace the explicit Stop-and-archive action. You can archive the retained folder later with a standard ZIP/TAR tool. Avoid changing device profiles or calibration during a scan; stop and start a new session instead.

## Android Camera

Open the existing preview, then tap **Scan export**. Choose the desired color, infrared and available motion streams. The scan page has optional project name/accuracy/CRS/datum fields, advanced control/settings import, snapshot rate and GNSS source. Choose **Start scan**. Grant camera/USB permission and precise location permission if using the built-in GNSS receiver. After a permission prompt, press Start again.

**Stop scan** finishes acquisition. **Export scan ZIP** uses the Android file picker to save an ordinary `.rscan.zip` wherever you choose. Scans remain in private app storage; **Saved scans** lets you select them again after returning to the app. Export backups before uninstalling or clearing app data. Interrupted sessions can also be selected, and retain their incomplete/failed manifest status. Capture stops when backgrounded. Returning to preview waits for the scan camera to close. Rotating the screen does not recreate the scan activity.

Motion streams are enabled only when the selected camera advertises them; no absent gyro/accelerometer readings are fabricated. Enabling unsupported color/IR profiles can still fail camera configuration; disable that optional stream or use the existing Viewer/Camera settings to choose compatible profiles.

## GNSS sources

| Platform | Built-in option | USB option |
|---|---|---|
| Windows | Windows Geolocation, subject to device/OS support and location permission. Only satellite-sourced fixes are usable as GNSS; other location estimates are retained but marked unusable. | Receiver exposed by its Windows driver as a COM port, emitting NMEA GGA/RMC at the selected baud. |
| Linux | Local gpsd service on 127.0.0.1:2947, connected to the built-in receiver through its supported driver. The app does not create/configure gpsd or assume all computers contain GNSS. | Direct NMEA serial device, such as /dev/ttyACM0 or /dev/ttyUSB0; the required OS driver and device permissions must already exist. gpsd can also handle a supported USB receiver. |
| Android | GPS_PROVIDER, with explicit precise location permission. Optional ellipsoid/MSL heights and accuracy are recorded only when the OS supplies them. Mock fixes are marked unusable. | User-selected USB serial receiver; pinned usb-serial-for-android drivers support common CDC ACM, FTDI, CP210x, PL2303 and CH34x adapters. Device-specific support still requires hardware testing. |

A receiver must emit supported NMEA text; a proprietary-only USB protocol is not decoded by the serial path. Set its baud/output using the receiver's configuration tools if needed. The software does not automatically modify receiver settings or provide RTK corrections. A built-in receiver and an external USB receiver are selectable alternatives; only the selected source is used for that session.

GNSS absence, denial or loss of fix does not turn camera-local points into zero-valued global positions. GNSS observations and original NMEA/gpsd data are retained separately. Fixes older than 2 seconds by host receive time (plus reported source age where available) are marked unusable for association. This is not hardware clock synchronization. A fix's reported quality/uncertainty is not an achieved scanner accuracy guarantee.

## What survives export

- **Readable clouds:** PLY ASCII 1.0, with XYZ in meters, organized pixel indices, RGB, infrared intensity where available, normals, classifications and a per-point validity bitmask.
- **Geometry:** right-handed optical axes (X right, Y down, Z forward), per-frame scanner-local coordinate scope, no applied global transform; intrinsic/extrinsic calibration and image dimensions.
- **Attributes:** RGB/IR are attached only when a calibrated image is within Â±50 ms host receive time. Unavailable attributes have an unset validity bit. Intensity is an infrared digital count, not calibrated reflectance. Normals are derived from neighboring valid depth samples with discontinuities rejected. Native SDK point labels are retained with their SDK taxonomy; they are not silently converted to LAS classification codes. Depth cameras without labels use classification -1.
- **Images/raw samples:** native SDK-decoded bytes with format, stride, dimensions, sample order, depth scale and timestamps; 16-bit PGM depth and RGB PPM where applicable. No proprietary sensor-packet decoder or private factory calibration tables are implied.
- **Calibration/image metadata:** scanner make/name, serial/firmware/product information when exposed, stream profiles, intrinsics/distortion coefficients, available stream-to-stream extrinsics, motion intrinsics and per-frame SDK metadata (including exposure/gain/timing when provided).
- **Motion/position:** timestamped camera accelerometer, gyro and SDK pose observations when enabled/supported, plus GNSS fixes/quality/uncertainty, original receiver data and time-domain information. Pose readings are not applied to depth clouds without a calibrated rig transform and registration solution.
- **Survey declarations:** optional control coordinates with units/CRS, known distances, required measurement accuracy, target datum/CRS and rig information. These are retained as declarations; achieved accuracy remains unspecified and unvalidated.

## Limits and validation

Original acquisition/export produces separate local clouds during handheld movement. Optional experimental local depth odometry adds a derived combined model; online tracking does not add automatic loop closure, survey adjustment or automatic georeferencing. Optional post-scan local loop verification is described in scan-reconstruction.md. GNSS gives antenna positions; mounting offsets, orientation, time synchronization and a verified registration solution are needed to position scanner points. Raw accelerometer integration is not used as an accurate trajectory. Target CRS/datum settings do not change the exported XYZ coordinate scope.

SDK2 depth streams exposed by the restored SDK can be scanned. Cameras without depth, including T265, cannot produce depth-derived point clouds. The existing separate SDK1 bridge remains available, but is not a direct source for this new SDK2 scan adapter. Existing legacy support and tools remain intact.

Hardware-free checks use real SDK software-device frames and independently decode the resulting files. The checks cover metric geometry, raw buffer ownership, RGB, normals, calibration, control metadata, invalid/stale GNSS and stale image rejection, motion units and archive contents. Real POSIX serial and gpsd client paths are exercised against synthetic receivers. See `VALIDATION.md` and the evidence ZIP for final totals and limits.

**Live D455/L515 scan sessions, physical built-in/USB GNSS receivers, Android on-device UI/lifecycle and long-duration operation still need validation.** No achieved survey accuracy, camera-to-GNSS alignment or global model accuracy is claimed. Existing camera SDK hardware results do not validate this new export layer.

The source/patches preserve the prior restored SDK base: master `50d06ec64d2c9b3d857ba0a1cb9cd04a38ef2160`, restored tree `9b5198766055524039dc5842d36a1fdd2d841f3b`. An incremental scan patch and a combined legacy-plus-scan patch are supplied. The packaged React Viewer remains the previous separate product; the new scan controls are in the native Viewer and Android Camera app.

# Scan package format 1.0.0

A `.rscan.tar` (desktop/CLI) or `.rscan.zip` (Android) is an ordinary archive. Extract it using a standard archive tool. The manifest identifies `format = realsense-scan-package`, `format_version = 1.0.0` and the exporter / SDK versions. Cloud members are ordinary PLY ASCII 1.0 files.

## Files

`manifest.json` contains completion status/error, scanner device information, project declarations, actual geometry coordinate scope/units, attribute definitions, timing policy, observed profiles/calibration/extrinsics and recording/drop/rate-limit counts. `status: recording` after interruption is not a completed scan. A failed session can retain useful partial files; do not treat it as fully captured.

`frames.jsonl` has one JSON object per saved camera sample. Video entries reference their native `.bin` and derived `.ply`, `.pgm` or `.ppm` files when available. Motion and pose observations are JSON records without a fabricated point cloud. File order need not equal capture time: nearby images can be written ahead of depth to preserve association. Use recorded timestamps/profile/frame numbers.

`gnss.jsonl` preserves receiver observations, original NMEA/gpsd content, checksum/fix validity, receiver time fields, host time, quality and optional uncertainty/altitudes. Invalid/unsupported NMEA sentences are retained, not promoted into valid fixes. A bad checksum cannot establish a fix. Non-ASCII receiver lines are retained as raw_nmea_hex, with raw_nmea null, so binary/noisy input cannot corrupt JSON output or establish a fix. Non-ASCII receiver lines are retained as raw_nmea_hex, with raw_nmea null, so binary/noisy input cannot corrupt JSON output or establish a fix. Non-ASCII receiver lines are retained as raw_nmea_hex, with raw_nmea null, so binary/noisy input cannot corrupt JSON output or establish a fix. An explicit no-fix result replaces the most recent usable fix; silent/stale data fails the age gate.

## Coordinates and units

Depth-derived XYZ: meters, right-handed optical axes X right, Y down, Z forward, local to each depth stream for each frame. No global transform is applied. `project.horizontal_crs` and `project.vertical_datum` are the user's intended reference, not the actual PLY positioning. `geometry.vertical_datum` remains null for camera-local clouds.

Intrinsics include width/height, fx/fy, ppx/ppy, distortion model name/enum and its coefficients. Extrinsics use SDK column-major rotation and translation in meters: target_point = R * source_point + translation. Profile UID and direction identify the source/target frames. Reverse transformations can be derived by the consumer. Failed/unavailable cross-device transforms are not invented.

Z16 `.bin` values are little-endian unsigned 16-bit native SDK depth counts with preserved row stride. Multiply by `depth_units_m_per_count` for meters; zero depth is invalid. PGM P5 stores the same counts in 16-bit big-endian order with max value 65535. RGB PPM P6 is packed RGB8. The original `.bin` remains authoritative for source image format/stride and padding. Multi-byte samples use little-endian on the delivered x64/arm64 targets. Native point clouds, when supplied by the SDK, are separately saved as packed float32 XYZ and optional uint8 labels.

The raw files are SDK-decoded native frame outputs before Viewer host filters. They are not raw proprietary sensor packets or unprocessed infrared-to-depth measurements. SDK source/version, pixel format, calibration, depth scale and timestamps supply the decoding information for these exported samples. Private factory tables and closed camera firmware are not recreated by this exporter.

## Point attributes

PLY properties: x y z (float), red green blue (uchar), intensity (ushort), nx ny nz (float), classification (int), validity_flags (uint), pixel_index (uint).

| Validity bit | Meaning |
|---|---|
| 1 | valid XYZ |
| 2 | mapped RGB available |
| 4 | mapped Y8/Y16 infrared intensity available |
| 8 | derived valid normal |
| 16 | measured native SDK classification (known classified label) |

Unmeasured values are zero with their validity bit unset; classification uses -1 when no labels were supplied. Zero RGB/intensity can be a real value when its bit is set. Invalid depth samples remain as organized entries with bit 1 unset. Do not discard the bitmask when importing to another format.

Normals use neighboring valid depth samples, face toward the scanner, and reject depth discontinuities. They are derived geometry, not a sensor measurement. Infrared intensity is a native digital count rather than calibrated reflectance. SDK point labels retain `rs2_point_cloud_label` values and a per-record taxonomy; UNKNOWN/UNDEFINED/INVALID labels are retained but do not assert a valid classification. They are not LAS/ASPRS codes. Native invalid/nonfinite geometry is flagged; original float/label binary data remains available.

Color and IR projections require available SDK extrinsics and an image within Â±50 ms host receive time. Source frame numbers, profile IDs, signed host time delta and transformation are recorded. This is approximate temporal association, not camera hardware synchronization or motion compensation. Stale images remain in the package as images but do not produce valid per-point RGB/intensity.

## Time and GNSS

`device_timestamp_ms` and `timestamp_domain` preserve the SDK clock. `host_utc_ms` is Unix epoch milliseconds; `host_monotonic_ms` is only comparable within this recording host/session. These are receipt times and do not establish a shared hardware time base.

GNSS association retains a fix snapshot for each frame, with validity and association age. Maximum usable age is 2000 ms, including provider age where reported. Missing fixes stay null; invalid/stale fixes are marked unusable. GNSS coordinates are not added to local XYZ. NMEA receiver datum/geoid model remains unspecified unless known/configured externally; GGA-reported MSL altitude and geoid separation are preserved separately, with ellipsoid height their sum when both exist. RMC has no invented altitude. Android ellipsoid and optional MSL altitudes are separate. Windows records its altitude reference (ellipsoid, geoid, terrain, surface or unspecified). Uncertainty fields retain provider meaning; they are not a scan accuracy certificate.

Camera accelerometer units are m/sÂ²; gyro units rad/s. Motion intrinsics and stream extrinsics identify sensor frames. SDK pose translations/velocities and quaternion/confidence are preserved in the SDK pose reference frame and are not applied to depth geometry.

## Survey declarations

See `project-settings.example.json`. Optional fields default to null/empty arrays. Control entries need id, xyz[3], explicit units and crs; per-point vertical_datum, uncertainty and observation metadata can also be supplied and are retained. Known distances use from/to IDs and positive distance_m. Required accuracy must be a positive number of meters. These inputs are declarations, not automatically observed/control-adjusted coordinates.

The optional rig object retains camera-to-antenna offset / camera-to-device transform declarations. No rig transform, target CRS conversion, vertical datum conversion, scan registration or accuracy certification is performed by this version. Keep original archive, calibration and raw images when importing clouds elsewhere.
