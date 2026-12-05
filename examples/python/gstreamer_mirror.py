#!/usr/bin/env python3
# Show a mirrored PS Eye preview using GStreamer's Python bindings.

import argparse
import os
from pathlib import Path
import sys


DEFAULT_DEVICE = (
    "/dev/v4l/by-id/"
    "usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0"
)


def frame_limit(value):
    limit = int(value)
    if not 0 <= limit <= 99999:
        raise argparse.ArgumentTypeError("choose 0 to 99999 frames")
    return limit


def main():
    parser = argparse.ArgumentParser(description="Show a mirrored PS Eye preview with GStreamer.")
    parser.add_argument("--device", default=os.environ.get("CAM", DEFAULT_DEVICE))
    parser.add_argument("--frames", type=frame_limit, default=0, help="stop after N frames; 0 runs until Ctrl+C")
    args = parser.parse_args()

    try:
        import gi
        gi.require_version("Gst", "1.0")
        from gi.repository import GLib, Gst
    except (ImportError, ValueError):
        parser.error("GStreamer Python bindings are missing; see examples/README.md")

    if not Path(args.device).is_char_device() or not os.access(args.device, os.R_OK | os.W_OK):
        parser.error("camera missing or inaccessible; check attachment and video group membership")
    Gst.init(None)

    # Set the device separately so paths are never interpreted as pipeline syntax.
    try:
        pipeline = Gst.parse_launch(
            "v4l2src name=camera do-timestamp=true ! "
            "video/x-raw,format=YUY2,width=320,height=240,framerate=30/1 ! "
            "queue max-size-buffers=2 leaky=downstream ! videoconvert ! "
            "videoflip video-direction=horiz ! ximagesink sync=false"
        )
    except GLib.Error as error:
        raise RuntimeError(f"Cannot build the preview pipeline: {error.message}") from error

    try:
        camera = pipeline.get_by_name("camera")
        camera.set_property("device", args.device)
        if args.frames:
            camera.set_property("num-buffers", args.frames)
        bus = pipeline.get_bus()
        if pipeline.set_state(Gst.State.PLAYING) == Gst.StateChangeReturn.FAILURE:
            raise RuntimeError("Cannot start preview; check the camera and WSLg display.")
        print("Mirrored preview. Press Ctrl+C in this terminal to stop.", flush=True)
        while True:
            # Poll with a short timeout so Python can handle Ctrl+C between waits.
            message = bus.timed_pop_filtered(
                Gst.SECOND, Gst.MessageType.ERROR | Gst.MessageType.EOS
            )
            if message is None:
                continue
            if message.type == Gst.MessageType.ERROR:
                error, debug = message.parse_error()
                raise RuntimeError(error.message)
            break
    finally:
        # NULL stops streaming and releases the camera even after an error.
        pipeline.set_state(Gst.State.NULL)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("Stopped.", file=sys.stderr)
        sys.exit(130)
    except (OSError, RuntimeError) as error:
        print(f"Error: {error}", file=sys.stderr)
        sys.exit(1)
