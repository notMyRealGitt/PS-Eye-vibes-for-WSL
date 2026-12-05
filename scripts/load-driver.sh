#!/bin/sh
# Load the saved PS Eye module after Linux boots; never change WSL's kernel.
set -eu
PATH=/usr/sbin:/usr/bin:/sbin:/bin
export PATH

if [ "$(id -u)" -ne 0 ]; then
  echo "Run this loader as root." >&2
  exit 1
fi
if [ -d /sys/module/gspca_ov534 ]; then
  echo "PS Eye driver is already loaded."
  exit 0
fi

release=$(uname -r)
module=/usr/local/lib/ps-eye/$release/gspca_ov534.ko
if [ ! -r "$module" ]; then
  echo "No PS Eye module installed for $release; skipping. Rebuild for this kernel to restore capture."
  exit 0
fi
vermagic=$(modinfo -F vermagic "$module")
if [ "${vermagic%% *}" != "$release" ]; then
  echo "Refusing PS Eye module with a different kernel release: $module" >&2
  exit 1
fi

# insmod retains the kernel's normal ABI/symbol-version checks. Never force it.
modprobe gspca_main
insmod "$module"
udevadm settle --timeout=5
echo "PS Eye driver loaded for $release."
