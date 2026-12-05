# Set up the PS Eye driver

Use this guide during [first-time setup](../README.md#first-time-setup) after
sharing and attaching the camera. Run commands in Ubuntu, starting from the
root of the cloned repo. Keep the PowerShell attachment loop running.

## 1. Check for an existing driver

```bash
uname -r
uname -m
modinfo gspca_ov534
```

If `modinfo` finds a driver supplied by your kernel, load it:

```bash
sudo modprobe gspca_ov534
v4l2-ctl --list-devices
```

Once the camera has a video node, return to the
[capture examples](../README.md#preview-photos-and-video). A driver supplied
by the kernel loads automatically on attachment; the repo's installer and
startup service are unnecessary in that case.

For an existing installation from this repo, check
`/sys/module/gspca_ov534` and `systemctl status ps-eye-driver.service` instead.
Its module lives outside the system module index, so `modinfo gspca_ov534`
can report a missing module even when it is loaded.

If no driver is available, continue below.

## 2. Choose a matching build

The recipe below targets **x86_64** and the stock WSL kernel
**`6.6.87.1-microsoft-standard-WSL2`**. It uses the repo's saved configuration
and a pinned Microsoft kernel source revision.

For a different kernel, obtain the matching source revision from
[Microsoft's WSL kernel repository](https://github.com/microsoft/WSL2-Linux-Kernel)
and the configuration for your running kernel, available from `/proc/config.gz`
when enabled. The saved `config/stock-6.6.87.1.config` is specific to its
kernel. A different release needs a separately validated build; this repo
does not provide a ready-made recipe for every WSL version.

The module must match the running release, configuration, and symbol versions.
Never rename an old module into another release directory or force-load it.
The following commands stop if the kernel or architecture differs.

If you already have a matching, tested `gspca_ov534.ko`, skip the build and go
to [installation](#5-install-automatic-driver-loading), passing its absolute
path to the installer.

## 3. Build the module

Install the build tools in Ubuntu:

```bash
sudo apt install build-essential flex bison dwarves libssl-dev libelf-dev \
  cpio gcc-13-plugin-dev git
```

From the repo root, prepare a fresh source directory:

```bash
test "$(uname -r)" = 6.6.87.1-microsoft-standard-WSL2 || exit 1
test "$(uname -m)" = x86_64 || exit 1
repo=$PWD
build="$repo/artifacts/build-6.6.87.1"
out="$repo/artifacts/rebuild-6.6.87.1"
test ! -e "$build" && test ! -e "$out" || exit 1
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

Review the configuration diff before building. The intended feature change is
`USB_GSPCA_OV534` from disabled to module (`n` to `m`). Compiler metadata and
tool capability entries may also change. Preserve compatibility and security
options; investigate unrelated changes. The printed kernel release must equal
`uname -r`.

Continue in the same terminal. The full build produces the symbol CRCs required
by `CONFIG_MODVERSIONS=y`; `modules_prepare` alone is insufficient. Allow time
and disk space for a kernel build. Adjust `-j4` to suit your machine's resources.

```bash
make -j4 LOCALVERSION= > build.log 2>&1 || exit 1
test -s Module.symvers || exit 1
test "$(make -s LOCALVERSION= kernelrelease)" = "$(uname -r)" || exit 1
mkdir "$out"
cp drivers/media/usb/gspca/gspca_ov534.ko "$out/gspca_ov534.with-btf.ko"
objcopy --remove-section .BTF --remove-section .BTF.ext \
  "$out/gspca_ov534.with-btf.ko" "$out/gspca_ov534.ko"
cp Module.symvers config.running build.log "$out/"
cp .config "$out/config.build"
scripts/diffconfig config.running .config > "$out/config.diff"
cd "$repo"
```

If the build fails, inspect `build.log` before retrying.
Removing the BTF sections avoids using debug type information from the rebuilt
kernel. The executable code and symbol-version checks are retained.

## 4. Load and test the new module

Close all camera readers. If replacing a loaded module, first stop the startup
service with `sudo systemctl stop ps-eye-driver.service` and unload the unused
subdriver with `sudo rmmod gspca_ov534`. Only stop the service if it is installed.
Do not unload the module while an application is using the camera.

Load the dependencies and the newly built module:

```bash
sudo modprobe gspca_main
sudo insmod "$out/gspca_ov534.ko"
sudo udevadm settle --timeout=5
v4l2-ctl --list-devices
```

With the camera attached and its video node present, test a still and a
10-second recording as your normal Linux user:

```bash
bash examples/camera.sh photo
bash examples/camera.sh record
```

Open the saved PNG and play the MKV from `artifacts/captures/` to confirm that
capture works before enabling the module at startup. If the device has a
different path, use the [CAM setting](../README.md#preview-photos-and-video).

## 5. Install automatic driver loading

After capture succeeds, install the tested module from the repo root:

```bash
sudo bash scripts/install-driver.sh "$out/gspca_ov534.ko"
systemctl is-enabled ps-eye-driver.service
systemctl status ps-eye-driver.service --no-pager
```

The expected results are `enabled` and `active (exited)`. The installer saves
the module under `/usr/local/lib/ps-eye/<kernel-release>/` and enables a
systemd service that loads it when Ubuntu starts. It uses the running WSL
kernel and retains its normal ABI checks.

If you already have a matching, tested `gspca_ov534.ko`, pass its absolute path
to the installer in place of `"$out/gspca_ov534.ko"`. The no-argument installer
command looks for a local artifact that is absent from a fresh clone.

After a WSL kernel update, start this guide again by checking for native driver
support. The service skips a kernel for which no matching module is installed;
its journal explains the skip. Installing a new module does not replace one
already loaded in memory.

Return to [using the camera](../README.md#preview-photos-and-video), or follow
[the reboot steps](../README.md#after-a-reboot-or-reconnection) next time.
