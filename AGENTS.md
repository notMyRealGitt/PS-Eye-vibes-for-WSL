# Agent handoff: PS Eye / WSL maintenance

Keep README.md focused on ordinary use. Inspect current state before acting.
Latest repair: 2026-12-03. Automatic service execution after a full WSL restart
and normal-user capture were verified on 2026-12-05. No manual driver load or
service restart was needed during that verification.

## Documentation rules

Write user documentation around the tasks someone needs to complete. The
README should briefly explain what the repo provides, then answer how to set
up a newly cloned repo on a fresh PC and how to use the camera after a reboot.

- Do not put verification dates, boot IDs, test-session reports, repair
  transcripts, or summaries of specific code changes in the README or routine
  user guides. Keep maintenance history and verification evidence in this file.
  Avoid wording such as "verified on ...", "the earlier override was removed",
  or "to reinstall the saved module" when explaining first-time setup.
- Do not lead with "Try it now" or capture commands before the camera is
  ready. Put prerequisites, installation, sharing, attachment, driver setup,
  and capture in the order the user must perform them. Include a clear check
  before proceeding to a step that depends on a working device.
- Do not assume a fresh clone contains ignored artifacts, a compiled `.ko`,
  installed system files, enabled services, or existing group membership.
  Explain how to obtain or build the matching driver. State actual kernel and
  architecture limits; a compatibility version belongs in setup instructions.
- Do not mix first-time installation with routine startup. After-reboot
  instructions should use automatic driver loading and repeat USB attachment.
  Reinstalling or manually loading the driver is not a normal reboot step.
  Explain kernel-update exceptions where they affect the user.
- Do not present past recovery actions as routine configuration instructions
  or prominent warnings in the README. For example, the `.wslconfig` rollback
  history belongs here. Include configuration advice in user guides only when
  it is needed for the current setup or a relevant troubleshooting case.
- Identify where each command runs: Ubuntu, normal Windows PowerShell, or
  Administrator PowerShell. Say when to keep a terminal or reconnect loop open
  and how to stop a preview. Do not leave these prerequisites implicit.
- Keep detailed driver builds in [docs/driver-setup.md](docs/driver-setup.md)
  and the short reboot checklist in [docs/after-reboot.md](docs/after-reboot.md).
  Link them from the README and keep shared commands consistent. Each guide
  should give enough context to follow it without the conversation history.
- Check documentation against the actual scripts and tracked files. Validate
  links and command syntax; do not claim a fresh-PC or hardware test was run
  merely because documentation checks passed.

## Critical: do not restore the VHD-only startup configuration

WSL 2.5.7 rejects an explicit kernelModules setting while using its default
kernel, raising WSL_E_CUSTOM_KERNEL_NOT_FOUND before the VM starts.
The [WSL source guard](https://github.com/microsoft/WSL/blob/master/src/windows/service/exe/WslCoreVm.cpp)
explicitly rejects this combination. A missing kernelModules entry is
**intentional**, not a configuration defect.

The user's November 14 recovery transcript establishes that this happened on
this PC. Removing that setting recovered WSL. A separate Windows checkout had
the correct rollback notes; this WSL checkout still had the outdated recipe.

On December 3, the agent mistakenly restored the same invalid setting before
receiving that transcript. It has now been removed again, preserving other keys.
The actual `C:\Users\stfn\.wslconfig` contains only `[wsl2]`.
Do not restore the invalid-config backup wholesale:

- November recovery backup:
  `C:\Users\stfn\.wslconfig.before-kernelModules-rollback-20261114-1155.bak`.
- Safe header-only config saved before the mistaken restoration:
  `C:\Users\stfn\.wslconfig.pseye-backup-20261203-195537`.
- Invalid config saved during the final correction:
  `C:\Users\stfn\.wslconfig.pseye-invalid-config-20261203-203944.bak`.

This setup now uses runtime loading after Ubuntu starts. Do not add kernel=,
kernelModules=, or a custom kernel to fix it. A custom kernel + matching VHDX
would be a different, separately validated project. The old VHDX remains only
as an unused artifact; it is not needed for camera startup.

## Post-restart verification: 2026-12-05

- New boot ID: `ffe65279-ce1d-4c00-b284-305fe79b7ae6`, same stock kernel
  `6.6.87.1-microsoft-standard-WSL2`.
- This boot's service journal records automatic loading at 10:54:40–10:54:41
  CET, PID 194: "PS Eye driver loaded". The service was enabled, active/exited,
  Result=success, ExecMainStatus=0. The module was present in /sys/module before
  any attachment/capture checks. No installer, manual insmod, or service start
  was invoked for this verification.
- Windows configuration still had no active kernel or kernelModules overrides.
- Camera initially showed Shared, not Attached, with no Linux USB camera/node.
  Reattached once using `--hardware-id 1415:2000`; the already loaded driver
  probed it. This was an attachment issue, not a driver startup failure.
- Normal-user photo and 10-second FFV1 recording passed: 300 decoded frames,
  320×240, 30 fps. Photo visually inspected. Strict decode with the regular
  output timestamp grid completed without warnings; original recording retained.
- Outputs under `artifacts/captures/`: `photo-20261205-110006.png`,
  `video-20261205-110010.mkv`, and its `.probe.json` / `.decode.log` files.

## Current implementation

- Windows: usbipd-win 5.3.0. Camera USB ID 1415:2000; last BUSID 1-12.
  It moved from port 1-6, so the new device instance was shared on December 3.
  Old disconnected sharing records were retained. Only the PS Eye was shared.
- Ubuntu-24.04, Ubuntu 24.04.4, x86_64, stock Microsoft kernel
  `6.6.87.1-microsoft-standard-WSL2`. /etc/wsl.conf already has
  [boot] systemd=true and was not changed by this repair.
- Driver: existing Linux gspca_ov534 / USB driver ov534. No driver source changes.
  Core GSPCA/V4L2 dependencies are provided by the stock module tree.
- Installed module:
  `/usr/local/lib/ps-eye/6.6.87.1-microsoft-standard-WSL2/gspca_ov534.ko`.
  Root:root, mode 0644. It is a persistent Ubuntu file, independent of /tmp or
  this checkout.
- Loader: `/usr/local/sbin/ps-eye-load-driver`, root:root mode 0755,
  installed from scripts/load-driver.sh.
- Unit: `/etc/systemd/system/ps-eye-driver.service`, root:root mode 0644,
  installed from config/ps-eye-driver.service and enabled for multi-user.target.
  Type=oneshot, RemainAfterExit=yes, TimeoutStartSec=10s. It is WantedBy, not a
  required dependency of the boot target. It uses neither /etc/wsl.conf's boot
  command nor Windows kernel overrides.
- The loader is idempotent, selects a module by the actual uname -r, checks
  vermagic, loads installed dependencies with modprobe, then uses absolute-path
  insmod and bounded udev settling. It keeps normal ABI/CRC checks enabled.
  If no module exists for a new kernel, it logs a skip rather than loading the
  old one. Other load failures appear in the service journal.
- Confirmed fresh load by stopping the service, unloading the unused subdriver,
  and starting the service again. Confirmed /sys/module/gspca_ov534, a successful
  active/exited service, enabled startup, root-owned files, and unchanged hash.
  A second direct loader invocation reported already loaded. Normal
  multi-user.target remained active. Installer rejected a different driver name
  before changing the installed binary. A subsequent normal-user photo capture
  passed and was visually inspected. These December 3 checks were followed by
  successful post-restart verification on December 5, recorded above.
- USB capture node was /dev/video0, root:video mode 0660 after udev settled.
  User stfn already belongs to video.
  Stable path:
  `/dev/v4l/by-id/usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0`.

Default installer command, from this checkout:

```bash
sudo bash scripts/install-driver.sh
```

It can instead accept an explicit matching gspca_ov534.ko path. It checks name
and release before installation and retains a backup if replacing a different
installed binary. It does not edit Windows configuration or /etc/wsl.conf.
Requires an already working systemd session, as present on this host.

## Troubleshoot in this order

1. If WSL refuses to start, inspect Windows .wslconfig first. Keep this setup
   on the stock kernel without kernelModules. Preserve unrelated settings.
2. In Ubuntu, check uname -r, systemctl status ps-eye-driver.service,
   journalctl -u ps-eye-driver.service, and /sys/module/gspca_ov534.
   modinfo by module name can legitimately fail: this additional module is
   loaded from /usr/local/lib, not installed in /lib/modules' index.
   Use modinfo on the absolute installed .ko path.
3. Check Windows usbipd list, then Linux lsusb -d 1415:2000, lsusb -t,
   v4l2-ctl --list-devices, device ownership, and fresh dmesg.
   Missing USB enumeration is a transport/attachment problem, not a rebuild cue.
4. If capture works but preview fails, test display separately. WSLg software
   rendering is verified; hardware rendering is not established.
5. After a WSL kernel update, check native OV534 support before rebuilding. If
   still absent, build/install a matching module. Never rename an old module
   into a new release directory, force-load it, or change kernel ABI checks to
   bypass rejection.

Use README's hardware-id attach command. The ID avoids stale BUSIDs.
USB/IP disconnected while idle on December 3 even though Ubuntu remained
running. usbipd-win's Application log recorded client releases. The cause is
unknown. A foreground --auto-attach loop detected a later disconnect and
reattached successfully; README recommends that mode. The temporary test loop
was stopped; no scheduled task or new Windows auto-attach service was added.
Reconnecting does not rescue a reader that already lost its device; rerun it.

The agent sandbox can block Windows interop (UtilBindVsockAnyPort) and libusb
(-99), and expose altered groups/readonly mounts. Check the actual host via the
normal escalation mechanism before drawing conclusions. Host administration
worked through wsl.exe --distribution Ubuntu-24.04 --user root --exec ....
Passwordless sudo was unavailable; never collect the user's password.

## Usage example checks: 2026-12-05

- Usage and dependencies for the expanded examples are in `examples/README.md`.
  All camera tests ran as normal user stfn, outside the agent sandbox. The
  existing driver service was active before testing; no driver installation,
  service restart, package installation, or Windows configuration edit was needed.
  The camera was Shared and was attached once using its hardware ID.
- Python's FFmpeg frame example captured 150 grayscale frames and saved a PGM.
  Its raw output uses a regular timestamp grid without dropping frames because
  passing through USB timestamps produced duplicate-DTS warnings. The corrected
  live run completed without those warnings. A synthetic-file snapshot matched
  FFmpeg's decoded pixels exactly.
- C++ built with C++17, `-Wall -Wextra -Wpedantic`, and OpenCV 4.6.0 without
  compiler warnings. Live headless and windowed edge processing each completed
  60 frames; file processing also passed. A live edge PNG was visually inspected.
  Windowed execution emitted a Qt warning about `/run/user/1000` being 0755;
  capture and output still succeeded. No runtime-directory permissions were changed.
- Python's GStreamer mirror preview completed 60 live frames. The shell
  GStreamer preview opened and stopped with SIGINT/EOS. A three-second WebM
  recording contained 90 VP8 frames at 320×240 and passed strict normalized
  decoding. Runtime GStreamer version was 1.24.2.
- Time-lapse captured three PNGs at one-second intervals. A PNG was visually
  inspected, and assembly produced a three-frame H.264 MP4 at 10 fps. Outputs
  and the test binary are retained under ignored `artifacts/examples-check/`.
  Missing-device, invalid-number, and existing-output rejection paths passed.
  Documentation links, shell snippets, and Python syntax were checked.
- The C++ GStreamer `appsink` example also built without compiler warnings and
  captured 150 live frames, saving `artifacts/examples-check/cpp-gstreamer-live.pgm`.
  A 30-frame synthetic run, PGM pixel-size checks, Ctrl+C with snapshot saving,
  invalid inputs, camera-open errors, and overwrite protection passed. Its binary
  is `artifacts/bin/gstreamer-frames`. The examples guide has eight numbered
  sections; its TOC anchors, local links, and shell snippets were checked.

## Verified capture and build record

- November 8: recognizable still, 32.000-second FFV1 clip / 959 decoded frames,
  959 unique frame hashes. Three zero timestamp intervals, none backwards,
  maximum gap 67 ms. Direct null-muxer DTS warnings concerned timestamps;
  strict decoding on a regular output timestamp grid logged no codec errors.
- December 3: examples/camera.sh photo, record, and software preview passed.
  Recording: 10.000 seconds / 300 frames, 320×240 at 30 fps. Strict normalized
  decode passed. Captures are in ignored artifacts/captures/. Missing-device,
  invalid-duration, and overwrite protection paths were also exercised.
- Only the modest 320×240 YUYV 30 fps mode was tested. Camera also advertises
  640×480 and raw Bayer; higher rates, latency and long-term stability unmeasured.
- Original module load warned about BTF referencing a rebuilt kernel's type
  table. The deployed copy has only .BTF/.BTF.ext removed. Executable .text and
  imported CRCs were compared before/after and are identical. The loader
  accepted the module without forcing checks and no new BTF warning.
- USB/IP status -104 on reader shutdown was consistent with URB cancellation;
  it was not evidence of a mid-recording failure. Two build objtool warnings
  concerned the unrelated AMD KVM module.

Installed/deployed .ko SHA-256:

```text
d3d05b1b9dc531ccbbc8f5371b0f25021605b2ae009e408505f91361c58c68ce
```

Original source was /tmp/pseye-kernel-6.6.87.1 (do not depend on it surviving).
Pinned Microsoft tag linux-msft-wsl-6.6.87.1,
commit 7573ea4347d2adc267f3de8852ecca885ec2cc9d.
Tools: GCC 13.3.0, binutils 2.42, pahole 1.25; vendor kernel reported GCC 11.2.
Original configuration is saved in config/stock-6.6.87.1.config.
Ignored artifacts/stock-6.6.87.1/ retains both module variants, Module.symvers,
running/build configs and diff, commit, build log, test clips/images, hashes and
timestamps, and legacy VHDX/raw images. scripts/package-modules.sh is a legacy
artifact utility, not a startup/install path. The unsafe wslconfig.example was
deleted.

Build/inspection packages already installed: build-essential, flex, bison,
dwarves/pahole, libssl-dev, libelf-dev, cpio, gcc-13-plugin-dev, Git, kmod,
usbutils, v4l-utils, FFmpeg/ffplay. qemu-utils is only for legacy image packaging.
No packages were installed during the December repair.

## Rebuild only when needed

For the exact recorded x86_64 kernel, use a fresh build/output directory.
For another kernel, select matching source/configuration again; this snapshot
is not generic. Keep the release/configuration and normal loader checks aligned.
CONFIG_MODVERSIONS=y requires matching symbol CRCs; modules_prepare alone is
insufficient, so the original work used a full build.

From the repo root:

```bash
test "$(uname -r)" = 6.6.87.1-microsoft-standard-WSL2 || exit 1
test "$(uname -m)" = x86_64 || exit 1
repo=$PWD
build="$repo/artifacts/build-6.6.87.1"
out="$repo/artifacts/rebuild-6.6.87.1"
mkdir -p "$repo/artifacts"
git clone --depth 1 --branch linux-msft-wsl-6.6.87.1 \
  https://github.com/microsoft/WSL2-Linux-Kernel.git "$build"
cd "$build"
test "$(git rev-parse HEAD)" = 7573ea4347d2adc267f3de8852ecca885ec2cc9d || exit 1
cp "$repo/config/stock-6.6.87.1.config" config.running
cp config.running .config
scripts/config --module USB_GSPCA_OV534
make LOCALVERSION= olddefconfig
scripts/diffconfig config.running .config
make -s LOCALVERSION= kernelrelease
```

Review the diff: expected functional change is USB_GSPCA_OV534 n -> m.
Toolchain metadata/capability changes occurred in the successful build.
Keep compatibility/security options; do not silently accept unrelated changes.

```bash
make -j12 LOCALVERSION= > build.log 2>&1
test -s Module.symvers
test "$(make -s LOCALVERSION= kernelrelease)" = "$(uname -r)" || exit 1
mkdir "$out"
cp drivers/media/usb/gspca/gspca_ov534.ko "$out/gspca_ov534.with-btf.ko"
objcopy --remove-section .BTF --remove-section .BTF.ext \
  "$out/gspca_ov534.with-btf.ko" "$out/gspca_ov534.ko"
cp Module.symvers config.running build.log "$out/"
cp .config "$out/config.build"
scripts/diffconfig config.running .config > "$out/config.diff"
```

Before installing a new build, close readers, stop the startup service, and
unload the unused subdriver if necessary. Temporarily load gspca_main and insert
the new .ko by absolute path with normal checks, then settle udev. Verify a still
and sustained modest-mode capture before enabling that binary at startup:

```bash
sudo bash "$repo/scripts/install-driver.sh" "$out/gspca_ov534.ko"
```

The installer does not replace a module already loaded in memory. Do not unload
a camera another application is using.
Do not install the rebuilt bzImage or configure a modules VHDX.

## Rollback and sources

`sudo systemctl disable --now ps-eye-driver.service` disables automatic loading.
It does not remove a module already loaded in the shared kernel. Close readers,
then use `sudo rmmod gspca_ov534` if an immediate unload is wanted.
Keep Windows .wslconfig free of this project's kernel/kernelModules overrides.
Leave binaries/build records available for diagnosis.

[WSL source guard](https://github.com/microsoft/WSL/blob/master/src/windows/service/exe/WslCoreVm.cpp),
[WSL configuration](https://learn.microsoft.com/en-us/windows/wsl/wsl-config),
[systemd unit dependencies](https://www.freedesktop.org/software/systemd/man/latest/systemd.unit.html),
[USB attachment](https://learn.microsoft.com/en-us/windows/wsl/connect-usb),
[pinned kernel build](https://github.com/microsoft/WSL2-Linux-Kernel/blob/linux-msft-wsl-6.6.87.1/README.md),
[kbuild versioning](https://docs.kernel.org/kbuild/modules.html).
