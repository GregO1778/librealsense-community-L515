#!/usr/bin/env python3
"""L515 streaming/recording smoke check; requires the patched pyrealsense2 build."""
import argparse
import math
from pathlib import Path
import pyrealsense2 as rs

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--serial", help="L515 serial number if more than one is connected")
parser.add_argument("--frames", type=int, default=60)
parser.add_argument("--bag", type=Path, help="Record to a new bag, then test playback")
args = parser.parse_args()
if args.frames < 1:
    parser.error("--frames must be positive")
if args.bag and args.bag.exists():
    parser.error("--bag already exists; choose a new file")

context = rs.context('{"inherit":false}')
devices = [d for d in context.query_devices(rs.product_line.L500)
           if d.supports(rs.camera_info.product_id)
           and d.get_info(rs.camera_info.product_id).lower() in ("0b64", "0b3d")]
if args.serial:
    devices = [d for d in devices if d.get_info(rs.camera_info.serial_number) == args.serial]
if len(devices) != 1:
    raise RuntimeError(f"Expected one L515, found {len(devices)}; connect a camera or use --serial")
device = devices[0]
serial = device.get_info(rs.camera_info.serial_number)
print(device.get_info(rs.camera_info.name), serial,
      "firmware", device.get_info(rs.camera_info.firmware_version))
print("Sensors:", [s.get_info(rs.camera_info.name) for s in device.query_sensors()])
assert math.isfinite(device.first_depth_sensor().get_depth_scale())
assert device.first_depth_sensor().get_depth_scale() > 0
rs.zero_order_invalidation()  # verifies the Python binding is restored

config = rs.config()
config.enable_device(serial)
config.enable_stream(rs.stream.depth, 640, 480, rs.format.z16, 30)
config.enable_stream(rs.stream.color, 1280, 720, rs.format.rgb8, 30)
config.enable_stream(rs.stream.infrared, 640, 480, rs.format.y8, 30)
config.enable_stream(rs.stream.confidence, 640, 480, rs.format.raw8, 30)
if args.bag:
    config.enable_record_to_file(str(args.bag.resolve()))
pipeline = rs.pipeline(context)
pipeline.start(config)
try:
    align = rs.align(rs.stream.color)
    for _ in range(args.frames):
        frames = pipeline.wait_for_frames(10000)
        depth = frames.get_depth_frame()
        color = frames.get_color_frame()
        infrared = frames.get_infrared_frame()
        confidence = frames.first_or_default(rs.stream.confidence)
        assert depth and color and infrared and confidence
        assert (depth.get_width(), depth.get_height()) == (640, 480)
        assert (confidence.as_video_frame().get_width(), confidence.as_video_frame().get_height()) == (640, 480)
        assert math.isfinite(depth.get_distance(320, 240))
        assert align.process(frames).get_depth_frame()
    print(f"PASS: {args.frames} depth/color/IR/confidence frames and alignment")
finally:
    pipeline.stop()

# Both objects cache the recording device; release it to finalize the bag index.
del pipeline, config

if args.bag:
    playback_config = rs.config()
    playback_config.enable_device_from_file(str(args.bag.resolve()), False)
    playback = rs.pipeline(context)
    profile = playback.start(playback_config)
    profile.get_device().as_playback().set_real_time(False)
    try:
        recorded = playback.wait_for_frames(10000)
        assert recorded.get_depth_frame() and recorded.get_color_frame()
        assert recorded.first_or_default(rs.stream.confidence)
        print("PASS: recorded L515 streams play back")
    finally:
        playback.stop()

# IMU is validated separately so image-stream synchronization cannot hide missing motion frames.
motion_config = rs.config()
motion_config.enable_device(serial)
motion_config.enable_stream(rs.stream.accel, rs.format.motion_xyz32f, 200)
motion_config.enable_stream(rs.stream.gyro, rs.format.motion_xyz32f, 200)
motion = rs.pipeline(context)
motion.start(motion_config)
try:
    seen = set()
    for _ in range(100):
        for frame in motion.wait_for_frames(10000):
            if frame.is_motion_frame():
                value = frame.as_motion_frame().get_motion_data()
                assert all(math.isfinite(x) for x in (value.x, value.y, value.z))
                seen.add(frame.get_profile().stream_type())
        if {rs.stream.accel, rs.stream.gyro} <= seen:
            break
    assert {rs.stream.accel, rs.stream.gyro} <= seen
    print("PASS: accelerometer and gyroscope streams")
finally:
    motion.stop()
