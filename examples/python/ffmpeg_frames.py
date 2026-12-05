#!/usr/bin/env python3
# Read grayscale PS Eye frames through FFmpeg and measure brightness and motion.

import argparse
import os
from pathlib import Path
import select
import shutil
import subprocess
import sys
import time


WIDTH, HEIGHT, FPS = 320, 240, 30
FRAME_BYTES = WIDTH * HEIGHT  # One byte per pixel in FFmpeg's gray format.
DEFAULT_DEVICE = (
    "/dev/v4l/by-id/"
    "usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0"
)


def frame_count(value):
    count = int(value)
    if not 1 <= count <= 99999:
        raise argparse.ArgumentTypeError("choose 1 to 99999 frames")
    return count


def read_frame(pipe):
    # Pipes can return part of a frame, so collect exactly FRAME_BYTES bytes.
    frame = bytearray()
    deadline = time.monotonic() + 10
    while len(frame) < FRAME_BYTES:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([pipe], [], [], remaining)[0]:
            raise RuntimeError("No complete frame for 10 seconds; check USB attachment.")
        chunk = os.read(pipe.fileno(), FRAME_BYTES - len(frame))
        if not chunk:
            if frame:
                raise RuntimeError("FFmpeg stopped in the middle of a frame.")
            return None
        frame.extend(chunk)
    return frame


def main():
    parser = argparse.ArgumentParser(description="Process PS Eye frames with FFmpeg.")
    parser.add_argument("--device", default=os.environ.get("CAM", DEFAULT_DEVICE))
    parser.add_argument("--input", type=Path, help="read a saved video instead of the camera")
    parser.add_argument("--frames", type=frame_count, default=150, help="maximum frames (default: 150)")
    parser.add_argument("--output", type=Path, help="save the last grayscale frame as a new .pgm file")
    args = parser.parse_args()

    if not shutil.which("ffmpeg"):
        parser.error("ffmpeg is missing; install it with sudo apt install ffmpeg")
    if args.output:
        if args.output.suffix.lower() != ".pgm":
            parser.error("--output must end in .pgm")
        if os.path.lexists(args.output):
            parser.error(f"refusing to overwrite: {args.output}")

    if args.input:
        if not args.input.is_file():
            parser.error(f"input video not found: {args.input}")
        source = ["-i", str(args.input)]
    else:
        if not Path(args.device).is_char_device() or not os.access(args.device, os.R_OK | os.W_OK):
            parser.error("camera missing or inaccessible; check attachment and video group membership")
        source = [
            "-f", "v4l2", "-input_format", "yuyv422", "-video_size", "320x240",
            "-framerate", str(FPS), "-i", args.device,
        ]

    # Only raw pixels go to stdout; FFmpeg's errors remain visible on stderr.
    # Raw pipes have no timestamps, so use frame numbers to avoid USB timestamp jitter.
    command = [
        "ffmpeg", "-hide_banner", "-loglevel", "error", "-nostdin", *source,
        "-map", "0:v:0", "-an", "-vf", "scale=320:240,format=gray,setpts=N/(30*TB)",
        "-frames:v", str(args.frames), "-fps_mode", "passthrough",
        "-c:v", "rawvideo", "-pix_fmt", "gray", "-f", "rawvideo", "pipe:1",
    ]
    process = subprocess.Popen(command, stdout=subprocess.PIPE, bufsize=0)
    previous = None
    count = 0
    started = time.monotonic()
    try:
        while count < args.frames:
            frame = read_frame(process.stdout)
            if frame is None:
                break
            count += 1
            # Count pixels whose brightness changed by more than 25 out of 255.
            changed = 0 if previous is None else sum(
                abs(current - old) > 25 for current, old in zip(frame, previous)
            )
            if count == 1 or count % FPS == 0 or count == args.frames:
                print(
                    f"Frame {count}: brightness={sum(frame) / FRAME_BYTES:.1f}/255, "
                    f"changed={100 * changed / FRAME_BYTES:.1f}%",
                    flush=True,
                )
            previous = frame

        if process.wait(timeout=10) != 0:
            raise RuntimeError("FFmpeg failed; see its error message above.")
        if previous is None:
            raise RuntimeError("No video frames were received.")
        if args.output:
            args.output.parent.mkdir(parents=True, exist_ok=True)
            # PGM is a grayscale image with a short header followed by raw pixels.
            with args.output.open("xb") as output:
                output.write(f"P5\n{WIDTH} {HEIGHT}\n255\n".encode("ascii"))
                output.write(previous)
            print(f"Saved: {args.output}")
        print(f"Processed {count} frames in {time.monotonic() - started:.2f} seconds.")
    finally:
        # Always release the camera, including on Ctrl+C or a read timeout.
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        process.stdout.close()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("Stopped.", file=sys.stderr)
        sys.exit(130)
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        print(f"Error: {error}", file=sys.stderr)
        sys.exit(1)
