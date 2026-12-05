#!/usr/bin/env bash
# Install a tested module and an optional systemd startup service in Ubuntu.
set -euo pipefail
export PATH=/usr/sbin:/usr/bin:/sbin:/bin

if [[ $# -gt 1 ]]; then
  echo "Usage: sudo bash scripts/install-driver.sh [MATCHING_MODULE.ko]" >&2
  exit 2
fi
if [[ $EUID -ne 0 ]]; then
  echo "Run this installer with sudo." >&2
  exit 1
fi
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
module=${1:-$repo/artifacts/stock-6.6.87.1/gspca_ov534.ko}
release=$(uname -r)
if [[ ! -f "$module" ]]; then
  echo "Module not found: $module. See AGENTS.md for rebuilding it." >&2
  exit 1
fi
vermagic=$(modinfo -F vermagic "$module")
if [[ "${vermagic%% *}" != "$release" || "$(modinfo -F name "$module")" != gspca_ov534 ]]; then
  echo "Expected gspca_ov534 built for $release; refusing installation." >&2
  exit 1
fi
systemctl show-environment > /dev/null

destination=/usr/local/lib/ps-eye/$release/gspca_ov534.ko
if [[ -e "$destination" ]] && ! cmp -s "$module" "$destination"; then
  cp -p -- "$destination" "$destination.backup-$(date +%Y%m%d-%H%M%S)"
fi
install -D -o root -g root -m 0644 "$module" "$destination"
install -o root -g root -m 0755 "$repo/scripts/load-driver.sh" /usr/local/sbin/ps-eye-load-driver
install -o root -g root -m 0644 "$repo/config/ps-eye-driver.service" /etc/systemd/system/ps-eye-driver.service
systemd-analyze verify /etc/systemd/system/ps-eye-driver.service
systemctl daemon-reload
systemctl enable --now ps-eye-driver.service
printf 'Installed: %s\nCheck: systemctl status ps-eye-driver.service\n' "$destination"
