# RealSense captured scan views, optional loop closure and ATLAScan exchange — 1.3

This experimental build adds both requested views: an accumulating combined model for handheld scanning and an inspector for original captured 3D frames. Live preview remains available. It also adds optional loop-drift correction after a scan and an ATLAScan-NXT exchange profile. Existing camera restorations, Android USB startup recovery, calibration/raw capture and GNSS logging are retained. Previous releases are unchanged.

## Android

Install RealSense-Camera-2.59.2-Scan-1.3-Android-arm64-x64.apk over the existing project Camera app. Application ID remains com.intel.realsense.camera; the same project certificate signs version code 10 / version name 2.59.2-scan.1.3. An in-place update retains saved scans. Do not uninstall or clear app data.

Open Scan export (or Saved scans / 3D scan on the connection screen). Leave Build combined model while scanning enabled and start. Combined model is the default view. Drag to orbit, pinch to zoom and use Fit captured data. Cyan points have repeated observations; purple points are new. These are observation colors, not measured RGB or a guarantee of complete coverage.

Select Captured 3D frames and use Previous / Next frame to inspect saved measurements. RGB appears when its validity flag is set. Live camera retains video preview. Stop scan finalizes the model. Saved scans reopens earlier data without requiring an attached camera.

After stopping, Correct loop drift checks nearby revisits and writes a separate corrected model only if verification and graph optimization succeed. Combined model displays the completed correction when available; Original combined model (before loop correction) allows comparison. Prepare ATLAScan export writes compatible PLYs and complete indexed attribute CSVs using extra storage. Export scan ZIP then includes those files with original images, calibration, motion, GNSS and control metadata.

## Windows and Linux

Use the new portable SDK package. In Viewer, open Export > Scan package, enable Build combined handheld model and start. Inspect captured 3D data opens the accumulating model or a saved PLY. Drag to orbit and scroll to zoom. Inspection is available without an attached camera. After a scan is stopped and archived, the inspector offers Correct loop drift in completed scan and Prepare ATLAScan export. Either action can also select a completed scan's manifest.json. Corrected results have their own view. Separate analysis/exchange TAR archives are written alongside the scan folder; original archives remain unchanged.

CLI utilities:

- rs-scan-export: existing acquisition; project JSON can set "reconstruction": true.
- rs-scan-loop-close COMPLETED_SCAN_DIRECTORY: optional local loop correction.
- rs-scan-atlascan-export COMPLETED_SCAN_DIRECTORY: native PLY exchange and complete attribute sidecars.

## Reconstruction limits

The online model uses experimental depth-only local point-to-plane ICP and 12 mm voxel surfels, anchored to the first accepted depth frame. Model input range is 0.15–6 m. Tracking runs up to 10 Hz independently of the archival snapshot rate, with bounded backlog; actual phone throughput remains unmeasured. Move slowly and retain overlapping corners or curved detail. Poor overlap, unconstrained planar geometry and excessive motion exclude a frame from the model. Return promptly to the last good view to recover. A gap exceeding two seconds since the last accepted frame requires a new scan.

No GNSS transform, survey adjustment, IMU trajectory integration or achieved accuracy is applied/claimed. The map holds at most 300,000 occupied voxels; new areas are excluded at capacity. Display sampling is bounded to 60,000 points (desktop draws a further subset); full occupied voxels remain in the model PLY. Original per-frame clouds retain their measured RGB, intensity, normals, classifications and validity flags. Derived model colors represent observation counts.

Online reconstruction has no automatic loop closure. Optional post-scan correction uses 10–64 selected positioned archival keyframes (up to 6,000 points each), nearby revisit candidates after meaningful travel, rigid registration in both directions, conservative geometric gates and anchored SE3 pose-graph optimization. This is local loop verification, not global place recognition. It can correct modest drift on overlapping revisits; it cannot reliably close a large drift or a scan that never revisits a suitable area. Repeated geometry may remain ambiguous. Use short scans and compare both models before relying on a correction. The corrected cloud can be sparser because it is rebuilt from selected archival snapshots, not every online depth sample. Keep at least the default 1 snapshot/second if later loop analysis matters.

Normal stop adds combined-model.ply, trajectory.jsonl and reconstruction.json. Successful optional correction adds combined-model-loop-corrected.ply, loop-trajectory.json and loop-closure.json, retaining all originals. Failure/no suitable loop retains the original model and records the analysis result. Interrupted operations may leave incomplete derived files; do not treat them as completed. No scan data is uploaded.

## ATLAScan-NXT compatibility

See ATLAScan-COMPATIBILITY.md. Import atlascan-*.ply from the extracted full scan archive, and retain its *.attributes.csv and atlascan-import-N.json files. PLY carries native geometry/RGB/normals; CSV preserves every original property with both imported-vertex and source-vertex indices. Unsupported attributes are not silently discarded from the export, but the current native importer does not automatically ingest their CSV/metadata into an ATLAScan project.

The frozen native ATLAScan provider successfully imports, saves and reopens the exchange data with exact tested RGB/normals and valid point counts. The current reconstructed runtime fails even a three-point standard PLY control in its native-import test harness (0xC0000005). This does not isolate a GUI defect or prove the full app fails; current full-application compatibility remains unverified. ATLAScan source/runtime files were not modified or bundled.

## Validation and provenance

Software-only checks cover rigid/composed motion, outliers, tracking loss and recovery, planar degeneracy, invalid input, bounds, SDK software-frame capture, loop/no-loop cases, preservation of original files, native exchange attributes and Android connection/cloud loading. See RELEASE.json and validation-and-build-recipes.zip for final counts and platform evidence.

Physical handheld scans, S22 Ultra/Android 16 operation, achieved accuracy and visual UI interaction still need validation. Windows computer-use initialization failed with “The directory name is invalid (os error 267)”; compilation/CLI startup checks are separate from visual validation.

Incremental patch base: USB-recovery commit 3f3547775ba9d5332461e298eb976080485006e8. Combined patch base: master 50d06ec64d2c9b3d857ba0a1cb9cd04a38ef2160, including previous camera restorations, scan export and USB fixes. A source ZIP and build recipes are included; private signing keys and ATLAScan binaries are excluded.
