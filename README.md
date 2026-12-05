# PS Eye in WSL

Access the PS Eye (`1415:2000`) through Linux's OV534/V4L2 driver.
Verified after restart on 2026-12-05: automatic driver loading, photo, and
10-second video (300 frames) at 320×240 / 30 fps.

## Try it now

From this repo in Ubuntu, run one example at a time:

```bash
bash examples/camera.sh preview   # live window; quit with q
bash examples/camera.sh photo     # save a PNG
bash examples/camera.sh record    # save 10 seconds of video
```

Files go into `artifacts/captures/` with timestamped names. Recording uses
lossless FFV1 in an MKV file, without audio. Existing files are never overwritten.

To choose a filename and recording length:

```bash
bash examples/camera.sh photo artifacts/my-photo.png
bash examples/camera.sh record artifacts/my-video.mkv 30
```

The [example script](examples/camera.sh) contains the FFmpeg/ffplay commands.
Set `CAM=/dev/video1` before a command to select a different capture node;
use `v4l2-ctl --list-devices` to identify it.

## Attach after reboot or reconnection

Keep Ubuntu open, then run in normal Windows PowerShell:

```powershell
$Usbipd = "$env:ProgramFiles\usbipd-win\usbipd.exe"
& $Usbipd attach --wsl --hardware-id 1415:2000 --auto-attach
```

Leave this command running while you use the camera in Ubuntu.
Ctrl+C stops the reconnect loop. For a one-time attachment, omit `--auto-attach`.

If it reports **Not shared**, run this once in **Administrator PowerShell**,
then retry attachment in the normal window:

```powershell
& "$env:ProgramFiles\usbipd-win\usbipd.exe" bind --hardware-id 1415:2000
```

## Driver startup

An optional Ubuntu systemd service loads the saved module after Linux starts:

```bash
systemctl status ps-eye-driver.service --no-pager
v4l2-ctl --list-devices
```

Automatic loading after a WSL restart was verified on 2026-12-05.
To reinstall it using the saved module:

```bash
sudo bash scripts/install-driver.sh
```

**Leave `kernel` and `kernelModules` unset in Windows' `.wslconfig`.**
The earlier module-only override prevented WSL startup and has been removed.

The module is stored under `/usr/local/lib/ps-eye/<kernel-release>/`.
Kernel updates may require a matching replacement module; the loader will not
try the old one on a different kernel. Build and recovery details are in [AGENTS.md](AGENTS.md).
