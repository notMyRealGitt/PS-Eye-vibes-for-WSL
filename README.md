# PS Eye in WSL

Use a PlayStation Eye USB camera (`1415:2000`) in Ubuntu on WSL 2. This repo
provides an installer and startup service for Linux's OV534 camera driver,
plus examples for live preview, photos, and video recording through V4L2.
Windows forwards the camera to Ubuntu using usbipd-win.

## First-time setup

Follow these steps in order. The instructions use Windows 11 and Ubuntu 24.04
on WSL 2. Run Linux commands from the root of your cloned repo unless a step
says otherwise. Live preview also needs WSLg.

### 1. Install the Windows tools

If you need to install WSL and Ubuntu, run this in **Administrator PowerShell**:

```powershell
wsl --install -d Ubuntu-24.04
```

Restart Windows if prompted, then open Ubuntu and finish creating your Linux
user account. Use `wsl --list --verbose` in PowerShell to check that Ubuntu is
running as version **2**. See [WSL installation](https://learn.microsoft.com/en-us/windows/wsl/install)
if you need to set up or convert an existing distribution.

Install [usbipd-win](https://learn.microsoft.com/en-us/windows/wsl/connect-usb)
in **Administrator PowerShell** if it is not already installed:

```powershell
winget install --interactive --exact dorssel.usbipd-win
```

### 2. Prepare Ubuntu

In **Ubuntu**, install the capture and device tools:

```bash
sudo apt update
sudo apt install ffmpeg v4l-utils usbutils kmod
```

Check that systemd is running; the driver installer needs it:

```bash
ps -p 1 -o comm=
```

The result should be `systemd`. If it is not, follow Microsoft's
[instructions to enable systemd](https://learn.microsoft.com/en-us/windows/wsl/systemd#how-to-enable-systemd),
restart WSL, and reopen Ubuntu before continuing.

Allow your Linux user to access the camera:

```bash
sudo usermod -aG video "$USER"
```

Run `newgrp video` to apply that membership in this terminal before continuing.

### 3. Share the camera from Windows

Plug in the PS Eye. In **Administrator PowerShell**, list devices and share
the camera with USB ID `1415:2000`:

```powershell
$Usbipd = "$env:ProgramFiles\usbipd-win\usbipd.exe"
& $Usbipd list
& $Usbipd bind --hardware-id 1415:2000
& $Usbipd list
```

Confirm that the camera is **Shared**. Sharing persists across reboots.
If Windows treats the camera as a new device after changing USB ports, repeat
this step for that device.

### 4. Attach the camera to Ubuntu

Keep Ubuntu open. In a **normal PowerShell** window, run:

```powershell
$Usbipd = "$env:ProgramFiles\usbipd-win\usbipd.exe"
& $Usbipd attach --wsl --hardware-id 1415:2000 --auto-attach
```

Leave this command running while using the camera. It reconnects the device
if it disconnects. Ctrl+C stops the reconnect loop; omit `--auto-attach` for
a single attachment. While attached, the camera is available to Linux and
cannot be used by Windows applications.

In **Ubuntu**, check that the camera is visible:

```bash
lsusb -d 1415:2000
```

Continue once this lists the camera. If it does not, check attachment before
setting up the driver.

### 5. Set up the Linux driver

A fresh clone does **not** include a compiled camera module. Follow the
[driver setup guide](docs/driver-setup.md) to check for a driver supplied by
your kernel or build, test, and install a matching module with automatic
startup. The included build recipe targets x86_64 WSL kernel
`6.6.87.1-microsoft-standard-WSL2`; other kernels need their own matching source
and configuration.

When driver setup is complete, check the capture device in **Ubuntu**:

```bash
v4l2-ctl --list-devices
```

The PS Eye should have a `/dev/video*` node. You can now use the capture
commands below.

## After a reboot or reconnection

For a standalone checklist, see [Start the PS Eye after a reboot](docs/after-reboot.md).

1. Plug in the camera and open **Ubuntu**. The installed startup service loads
   the driver automatically. If your kernel supplies the driver, it loads on
   camera attachment.
2. Open **normal PowerShell** and start attachment:

   ```powershell
   $Usbipd = "$env:ProgramFiles\usbipd-win\usbipd.exe"
   & $Usbipd attach --wsl --hardware-id 1415:2000 --auto-attach
   ```

   Leave this window running. If it reports **Not shared**, repeat
   [the sharing step](#3-share-the-camera-from-windows) in Administrator
   PowerShell, then retry.
3. From the repo root in **Ubuntu**, start a preview or another capture command:

   ```bash
   bash examples/camera.sh preview
   ```

Driver installation is a one-time step for each kernel version. If a disconnect
interrupts a preview or recording, rerun that command after attachment recovers.

## Preview, photos, and video

Run one command at a time in **Ubuntu**. Close other applications using the
camera first.

```bash
bash examples/camera.sh preview   # live window; quit with q
bash examples/camera.sh photo     # save a PNG
bash examples/camera.sh record    # save 10 seconds of video
```

The examples use 320×240 YUYV at 30 fps. Files go into `artifacts/captures/`
with timestamped names. Recording uses lossless FFV1 in an MKV file, without
audio. Existing files are never overwritten.

To choose a filename and recording length:

```bash
bash examples/camera.sh photo artifacts/my-photo.png
bash examples/camera.sh record artifacts/my-video.mkv 30
```

The [example script](examples/camera.sh) contains the FFmpeg/ffplay commands.
It selects the PS Eye by its stable device path. If your camera has a different
path, identify its capture node with `v4l2-ctl --list-devices` and set `CAM`:

```bash
CAM=/dev/video1 bash examples/camera.sh preview
```

For more ways to use the camera, see the [examples guide](examples/README.md):

| Example | What it does |
| --- | --- |
| [Python + FFmpeg](examples/python/ffmpeg_frames.py) | Read raw frames, measure brightness and motion, save a grayscale image |
| [Python + GStreamer](examples/python/gstreamer_mirror.py) | Build a pipeline and show a mirrored preview |
| [C++ + OpenCV](examples/cpp/opencv_preview.cpp) | Preview video, toggle edge detection, save PNG snapshots |
| [C++ + GStreamer](examples/cpp/gstreamer_frames.cpp) | Read frames through appsink, measure brightness, save a grayscale image |
| [GStreamer](examples/gstreamer.sh) | Preview video or record a VP8 WebM clip |
| [FFmpeg time-lapse](examples/ffmpeg-timelapse.sh) | Capture a photo sequence at regular intervals |

The guide includes dependencies, build commands, and examples for processing
saved footage without a camera or display.

## Troubleshooting

- **Camera missing from `lsusb`:** run `usbipd list` in another PowerShell
  window and check for **Attached**. Repeat sharing or attachment as needed.
- **USB camera visible, but no capture device:** if you installed this repo's
  driver service, inspect it in Ubuntu:

  ```bash
  uname -r
  systemctl status ps-eye-driver.service --no-pager
  journalctl -u ps-eye-driver.service -b --no-pager
  ls -d /sys/module/gspca_ov534
  ```

  `active (exited)` is normal for this service. After a kernel update, follow
  [driver setup](docs/driver-setup.md) again to check for native support or
  install a matching module.
- **Permission denied:** run `id -nG` in the terminal used for capture and
  check for `video`. Apply the group membership from step 2 with `newgrp video`.
- **Photos work, but preview fails:** check your
  [WSLg display setup](https://learn.microsoft.com/en-us/windows/wsl/tutorials/gui-apps).
