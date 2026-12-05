# Camera examples

**Contents**

1. [Before you start](#1-before-you-start)
2. [Preview, photos, and lossless video with FFmpeg](#2-preview-photos-and-lossless-video-with-ffmpeg)
3. [Process frames in Python with FFmpeg](#3-process-frames-in-python-with-ffmpeg)
4. [Make a mirrored preview in Python with GStreamer](#4-make-a-mirrored-preview-in-python-with-gstreamer)
5. [Preview and edge detection in C++ with OpenCV](#5-preview-and-edge-detection-in-c-with-opencv)
6. [Process frames in C++ with GStreamer](#6-process-frames-in-c-with-gstreamer)
7. [Preview and WebM recording with GStreamer](#7-preview-and-webm-recording-with-gstreamer)
8. [Make a time-lapse with FFmpeg](#8-make-a-time-lapse-with-ffmpeg)

## 1. Before you start

Use these examples after [setting up and attaching the camera](../README.md#first-time-setup).
Run commands from the repo root in **Ubuntu**, as your normal Linux user.
Keep the PowerShell USB attachment loop open, and close other camera readers.

Check the camera before running an example:

```bash
lsusb -d 1415:2000
v4l2-ctl --list-devices
```

Continue once the PS Eye appears with a `/dev/video*` capture node. All camera
examples request **320×240 YUYV at 30 fps**, without audio. GStreamer calls the
same pixel format `YUY2`. Preview windows need WSLg; saving and processing
frames can run without a display. After a USB disconnect, wait for attachment
to recover and rerun the example.

| Task | Example | Dependencies beyond camera setup |
| --- | --- | --- |
| Preview, take a photo, record lossless video | [camera.sh](camera.sh) | FFmpeg / ffplay |
| Process frames in Python | [python/ffmpeg_frames.py](python/ffmpeg_frames.py) | Python 3 and FFmpeg; no pip packages |
| Make a mirrored preview in Python | [python/gstreamer_mirror.py](python/gstreamer_mirror.py) | Python GStreamer bindings and runtime plugins |
| Preview, detect edges, save snapshots in C++ | [cpp/opencv_preview.cpp](cpp/opencv_preview.cpp) | C++17 compiler, pkg-config, OpenCV 4 |
| Process frames in C++ with GStreamer | [cpp/gstreamer_frames.cpp](cpp/gstreamer_frames.cpp) | C++17 compiler, pkg-config, GStreamer development packages |
| Preview or record compressed WebM video | [gstreamer.sh](gstreamer.sh) | GStreamer tools and plugins |
| Capture a time-lapse photo sequence | [ffmpeg-timelapse.sh](ffmpeg-timelapse.sh) | FFmpeg |

Each program starts with a short description and has a `--help` option.
The scripts use the PS Eye's stable `/dev/v4l/by-id/` path. For another device,
find its capture node with `v4l2-ctl --list-devices` and set `CAM`, for example:

```bash
CAM=/dev/video1 python3 examples/python/ffmpeg_frames.py --frames 150
```

The Python and C++ programs also accept `--device`. Use `--device=/dev/video1`
for the C++ examples. Output commands refuse to replace existing
files; choose a new filename when repeating a command.

## 2. Preview, photos, and lossless video with FFmpeg

Install the tools in Ubuntu if needed:

```bash
sudo apt install ffmpeg
```

```bash
bash examples/camera.sh preview
bash examples/camera.sh photo
bash examples/camera.sh record artifacts/captures/source.mkv 5
```

Press **q** to close the preview. Photos are PNGs, and recordings use lossless
FFV1 in Matroska. Omit the output path to use a timestamped name under
`artifacts/captures/`. See the script for the input options and exposure warmup.
The [FFmpeg V4L2 documentation](https://ffmpeg.org/ffmpeg-devices.html#video4linux2_002c-v4l2)
explains how to select another advertised capture mode.

## 3. Process frames in Python with FFmpeg

Install Python and FFmpeg in Ubuntu if needed:

```bash
sudo apt install python3 ffmpeg
```

```bash
python3 examples/python/ffmpeg_frames.py --frames 150 \
  --output artifacts/captures/gray.pgm
```

This captures about five seconds. FFmpeg converts the video to grayscale and
sends raw pixels through a pipe to Python. Python reports average brightness
and the percentage of pixels that changed between adjacent frames. The last
frame is saved as a PGM image; omit `--output` to process without saving.

The example uses only Python's standard library. `read_frame()` collects a
complete image even when a pipe read returns only part of it, and times out
if capture stalls. Replace the brightness calculation with your own frame
processing. Frame differences also respond to noise, camera movement, and
exposure changes; they are a simple starting point for motion detection.

To process saved footage, use the `source.mkv` recording from the FFmpeg
example above:

```bash
python3 examples/python/ffmpeg_frames.py \
  --input artifacts/captures/source.mkv --frames 60
```

Saved video is resized to 320×240 and processed as fast as it can be decoded.
`--frames` is a maximum; a shorter video ends at its last frame. Live capture
and file processing both stop with **Ctrl+C** and release the FFmpeg process.
To view the grayscale snapshot through WSLg, run:

```bash
SDL_RENDER_DRIVER=software ffplay -hide_banner artifacts/captures/gray.pgm
```

Press **q** to close the image.

## 4. Make a mirrored preview in Python with GStreamer

Install the Python bindings and runtime packages in Ubuntu:

```bash
sudo apt install python3-gi python3-gst-1.0 gir1.2-gstreamer-1.0 \
  gstreamer1.0-plugins-base gstreamer1.0-plugins-good gstreamer1.0-x
```

```bash
/usr/bin/python3 examples/python/gstreamer_mirror.py
```

This uses GStreamer's Python API to build a pipeline, flip frames horizontally,
and display them through WSLg. Press **Ctrl+C** in the Ubuntu terminal to stop.
To close automatically after about five seconds of camera frames:

```bash
/usr/bin/python3 examples/python/gstreamer_mirror.py --frames 150
```

The program listens for errors and end-of-stream messages on GStreamer's bus
and always returns the pipeline to `NULL` to release the camera. Change
[`videoflip`](https://gstreamer.freedesktop.org/documentation/videofilter/videoflip.html)
or insert other elements to try different effects. Use Ubuntu's system Python
for the apt-installed bindings; a separate virtual environment may not see them.

## 5. Preview and edge detection in C++ with OpenCV

Install the development packages in Ubuntu:

```bash
sudo apt install g++ pkg-config libopencv-dev
```

Build the program from the repo root. The binary goes into the ignored
`artifacts/` directory:

```bash
mkdir -p artifacts/bin
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 \
  examples/cpp/opencv_preview.cpp -o artifacts/bin/opencv-preview \
  $(pkg-config --cflags --libs opencv4)
```

```bash
artifacts/bin/opencv-preview
```

In the window, press **e** to toggle Canny edges, **s** to save the displayed
frame as a PNG under `artifacts/captures/`, and **q** or **Esc** to quit.
Closing the window also stops capture. Camera capture skips 30 frames first
to let exposure settle. The program checks the negotiated camera mode instead
of assuming every property request succeeded.

To save an edge image without opening a window:

```bash
artifacts/bin/opencv-preview --headless --edges --frames=60 \
  --output=artifacts/captures/edges.png
```

`--output` saves the last processed frame on exit. OpenCV option values use `=`.
The default frame limit is zero, which runs until you quit or reach the end of
a video file. **Ctrl+C** also stops capture. To process the recording from the
FFmpeg example without a display:

```bash
artifacts/bin/opencv-preview --headless --edges --frames=60 \
  --input=artifacts/captures/source.mkv \
  --output=artifacts/captures/file-edges.png
```

File input uses OpenCV's FFmpeg backend. The
[VideoCapture reference](https://docs.opencv.org/4.x/d8/dfe/classcv_1_1VideoCapture.html)
describes capture properties; the
[HighGUI reference](https://docs.opencv.org/4.x/d7/dfc/group__highgui.html)
explains window events and keyboard handling.

## 6. Process frames in C++ with GStreamer

Install the compiler, development headers, and runtime plugins in Ubuntu:

```bash
sudo apt install g++ pkg-config libgstreamer1.0-dev \
  libgstreamer-plugins-base1.0-dev gstreamer1.0-plugins-base \
  gstreamer1.0-plugins-good
```

Build from the repo root:

```bash
mkdir -p artifacts/bin
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 \
  examples/cpp/gstreamer_frames.cpp -o artifacts/bin/gstreamer-frames \
  $(pkg-config --cflags --libs gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0)
```

Capture 150 frames and save the last frame as a grayscale image:

```bash
artifacts/bin/gstreamer-frames --frames=150 \
  --output=artifacts/captures/gstreamer-gray.pgm
```

This runs without a display. GStreamer captures YUY2, converts it to `GRAY8`,
and delivers samples to C++ through `appsink`. The program reports average
brightness and copies each frame using its row stride, which accounts for
padding between rows. The copied pixels are available for your own processing.
See the [appsink API](https://gstreamer.freedesktop.org/documentation/applib/gstappsink.html)
and [video frame API](https://gstreamer.freedesktop.org/documentation/video/video-frame.html)
for sample ownership and pixel access.

Omit `--output` to process frames without saving. The default is 150 frames,
about five seconds of camera video. **Ctrl+C** stops early and saves the last
completed frame if an output was requested. A stalled stream times out after
ten seconds, and cleanup returns the pipeline to `NULL` to release the camera.
Use `--help` for options, including `--device` and GStreamer's debug settings.

To try the same pipeline with generated video and no camera:

```bash
artifacts/bin/gstreamer-frames --test-source --frames=30 \
  --output=artifacts/captures/gstreamer-pattern.pgm
```

Both output commands require a new filename. View a PGM with the `ffplay`
command in [the Python frame example](#3-process-frames-in-python-with-ffmpeg).

## 7. Preview and WebM recording with GStreamer

Install the runtime packages in Ubuntu:

```bash
sudo apt install gstreamer1.0-tools gstreamer1.0-plugins-base \
  gstreamer1.0-plugins-good gstreamer1.0-x
```

Start a preview:

```bash
bash examples/gstreamer.sh preview
```

Stop it with **Ctrl+C** in its Ubuntu terminal before recording. The preview
uses `ximagesink` for software display through WSLg's X11 connection. Its
queue drops old frames when display falls behind.

Record a clip without a preview window:

```bash
bash examples/gstreamer.sh record
bash examples/gstreamer.sh record artifacts/captures/clip.webm 5
```

The default is ten seconds with a timestamped filename. Clips use lossy VP8
in WebM. The source produces `30 × SECONDS` frames, so the duration is nominal
and capture takes longer if frames arrive slowly. The pipeline converts YUY2
to I420 for `vp8enc`, then passes encoded frames to `webmmux`.

A finite source sends an end-of-stream event to finish the file. The script
also uses `gst-launch-1.0 -e` so **Ctrl+C** requests finalization. If interrupted,
the clip may be shorter than requested. The output is opened exclusively and
passed to `fdsink`, which prevents overwrites even when filenames contain
spaces. GStreamer pipelines connect elements with `!`; see
[gst-launch](https://gstreamer.freedesktop.org/documentation/tools/gst-launch.html)
and [vp8enc](https://gstreamer.freedesktop.org/documentation/vpx/vp8enc.html)
for the pipeline syntax and encoder settings.

## 8. Make a time-lapse with FFmpeg

Capture twelve PNGs, five seconds apart, in a new directory:

```bash
bash examples/ffmpeg-timelapse.sh 12 5 artifacts/captures/desk
```

The script skips an initial second for exposure and uses FFmpeg's
[`fps` filter](https://ffmpeg.org/ffmpeg-filters.html#fps) to sample the video.
It keeps the camera open between photos. The directory must be new; omitting
it creates a timestamped directory. Omit all arguments for twelve photos at
five-second intervals. Press **Ctrl+C** to stop early and retain completed
photos.

To assemble that sequence into a short H.264 MP4 at ten photos per second:

```bash
ffmpeg -hide_banner -nostdin -n -framerate 10 -start_number 1 \
  -i artifacts/captures/desk/frame-%05d.png \
  -an -c:v libx264 -pix_fmt yuv420p artifacts/captures/desk.mp4
```

The playback rate is independent of the capture interval: twelve photos at
10 fps make a 1.2-second clip. Choose a new directory for the next sequence.
