# Start the PS Eye after a reboot

Use these steps after completing [first-time setup](../README.md#first-time-setup).
Driver loading is automatic; repeat the Windows attachment each session.

## 1. Open Ubuntu

Plug in the camera, open Ubuntu, and keep its terminal open.

## 2. Attach the camera from Windows

In **normal PowerShell**, run:

```powershell
$Usbipd = "$env:ProgramFiles\usbipd-win\usbipd.exe"
& $Usbipd attach --wsl --hardware-id 1415:2000 --auto-attach
```

Leave this command running while using the camera. It reconnects if the device
disconnects. Ctrl+C stops the reconnect loop.

If it reports **Not shared**, repeat the
[sharing step](../README.md#3-share-the-camera-from-windows) in Administrator
PowerShell, then retry attachment here.

## 3. Check the camera in Ubuntu

Go to your checkout, adjusting the path if you cloned elsewhere:

```bash
cd ~/PS-Eye-vibes-for-WSL
lsusb -d 1415:2000
v4l2-ctl --list-devices
```

Continue once the camera is listed and has a `/dev/video*` capture node.

## 4. Start a preview

In the same Ubuntu terminal, run:

```bash
bash examples/camera.sh preview
```

Press **q** to quit. For photos and recordings, see the
[capture commands](../README.md#preview-photos-and-video).

If a disconnect interrupts capture, rerun the command after attachment
recovers. For a missing camera or driver, see
[troubleshooting](../README.md#troubleshooting). After a WSL kernel update,
check [driver setup](driver-setup.md) for matching driver support.
