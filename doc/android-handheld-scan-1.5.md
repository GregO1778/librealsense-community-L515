# Android handheld scan recovery 1.5

Start scan begins accumulation: move the camera slowly while retaining substantial overlapping depth detail. The displayed combined model contains accepted aligned depth samples, rather than a live video image. Stop scan finalizes the model and original scan package. Export scan ZIP retains calibration, original measurements, and metadata.

Start/Stop and capture status are now beside the view. The model reports aligned/excluded frame counts and the tracker state. Cyan indicates repeated observations; purple indicates newly observed geometry, not measured RGB or validated coverage. Use Fit captured data, drag to orbit, and pinch to zoom. Live camera and captured-frame inspection remain available in the view selector.

Saved snapshots per second controls archival images and frame clouds. Depth tracking separately attempts up to 10 Hz, subject to processing and queue backpressure. Motion data can be recorded, but the existing tracker uses depth-only point-to-plane ICP, not inertial fusion. GNSS is recorded without positioning the model.

Lost/uncertain tracking excludes frames from the model while original samples continue to be archived. Pause and return toward the last tracked view. A gap over two seconds from the last accepted frame requires starting a new scan. Flat planes, low overlap, rapid movement and repeated geometry can prevent alignment. This remains experimental local tracking, not validated unrestricted SLAM or survey reconstruction. Post-scan loop correction remains optional and preserves the original model.

The confirmed Android 1.4 crash with motion enabled was double deletion of Device-owned sensors: capability enumeration called Sensor.close, then Device.close deleted the same handles again. The scan now borrows those sensors for inspection and leaves their deletion to Device.close. The SDK native binaries and tracking algorithm are unchanged.

To delete one scan: open Saved scans, select it, then use Delete selected saved scan and confirm its folder name. Deletion removes only that scan from private app storage and cannot be undone; export first if needed. Exported ZIPs remain in the folder you chose in Android Files. Clearing Android app storage removes all scans and settings.
