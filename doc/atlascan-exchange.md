# ATLAScan-NXT export contract and test limits

The target was inspected read-only at <separate ATLAScan-NXT workspace>

Prepare ATLAScan export is available after stopping/selecting a completed scan; the CLI equivalent is rs-scan-atlascan-export SCAN_DIRECTORY. It uses extra storage. Original PLY/raw/calibration files are retained. The full exported ZIP/TAR contains:

- atlascan-*.ply: ASCII PLY 1.0; double XYZ in meters; standard RGB/normals when present; invalid XYZ removed according to source flags/finite coordinates. Coordinates are unchanged.
- *.ply.attributes.csv: imported vertex index, original source vertex index and every original PLY property value, including intensity, classification, validity flags, pixel indices and observation counts where present.
- atlascan-import-N.json: source/target cloud mapping, valid/invalid counts, units/axes/scope, attribute policy and the complete original measurement manifest. Each preparation uses a new index revision, retaining earlier indices.
- The original manifest, frames.jsonl, raw samples, depth/color images, calibration, GNSS/motion and project survey declarations.

Import only atlascan-*.ply as point clouds. Keep all sidecars and original measurements. The native importer loads geometry, RGB and normals (its normal layer is called Inclination). Other attributes remain in CSV and require a consumer adapter/manual processing to become native ATLAScan channels. PLY alone does not carry the complete scan package. No .atlasproj is fabricated.

Coordinates retain the scanner optical convention X right / Y down / Z forward for each frame; combined models retain the first accepted optical reference. They are not automatically Z-up, globally positioned or transformed to the declared target CRS/vertical datum. Orient/register the model explicitly in the target workflow. GNSS antenna positions and survey controls remain separate observations/declarations. No achieved measurement accuracy is claimed. RealSense classification codes and validity flags are not LAS classes or ATLAScan Model status bits.

Actual native tests used disposable processes and synthetic clouds. The frozen original provider imported raw, combined and corrected exports, then saved/reopened exact native channel data. The dedicated profile imported a three-valid-point RGB/normal fixture and a 2,301-point combined model. The test compares native RGB and normal payload SHA-256 hashes against independently packed expected values and checks point counts, source preservation and save/reopen equality. The native importer may create an all-zero Reflectance layer for an uncolored model; that default is not measured infrared intensity. An earlier inference that observation counts populated that layer was disproved by inspecting its all-zero payload.

The current reconstructed provider enumerates the PLY filter but its disposable native import probes fail with 0xC0000005 on even the three-point standard control. The frozen provider passes that same control. This narrows the unresolved test failure away from the RealSense file layout; it does not identify the current-runtime root cause or establish GUI compatibility. No fix was attempted in the separate ATLAScan project. Use the included synthetic compatibility samples for a manual current-app test, and retain this limitation until that test passes.
