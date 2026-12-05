#!/usr/bin/env bash
# Simple PS Eye examples using FFmpeg and V4L2. No additional packages needed.
set -euo pipefail

usage() {
  echo "Usage: bash examples/camera.sh preview | photo [FILE.png] | record [FILE.mkv] [SECONDS]"
  echo "Defaults: timestamped files in artifacts/captures/, 10-second recordings."
  echo "Set CAM to use another capture device; close other camera readers first."
}

mode=${1:-help}
case "$mode" in
  help|-h|--help) usage; exit 0 ;;
  preview) [[ $# -eq 1 ]] || { usage >&2; exit 2; } ;;
  photo) [[ $# -le 2 ]] || { usage >&2; exit 2; } ;;
  record) [[ $# -le 3 ]] || { usage >&2; exit 2; } ;;
  *) usage >&2; exit 2 ;;
esac

seconds=${3:-10}
if [[ "$mode" == record && ! "$seconds" =~ ^[1-9][0-9]{0,4}$ ]]; then
  echo "Recording length must be a whole number from 1 to 99999 seconds." >&2
  exit 2
fi

cam=${CAM:-/dev/v4l/by-id/usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0}
if [[ ! -c "$cam" ]]; then
  echo "Camera not found: $cam" >&2
  echo "Attach the PS Eye with usbipd and ensure its driver is loaded. See README.md." >&2
  exit 1
fi
if [[ ! -r "$cam" || ! -w "$cam" ]]; then
  echo "Cannot access $cam. Check the device's permissions and your video group membership." >&2
  exit 1
fi

input=(-f v4l2 -input_format yuyv422 -video_size 320x240 -framerate 30 -i "$cam")
if [[ "$mode" == preview ]]; then
  # Software rendering is known to work through WSLg on this host. Quit with q.
  exec env SDL_RENDER_DRIVER=software ffplay -hide_banner "${input[@]}"
fi

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
stamp=$(date +%Y%m%d-%H%M%S)
if [[ "$mode" == photo ]]; then
  output=${2:-$repo/artifacts/captures/photo-$stamp.png}
else
  output=${2:-$repo/artifacts/captures/video-$stamp.mkv}
fi
if [[ -e "$output" ]]; then
  echo "Refusing to overwrite: $output" >&2
  exit 1
fi
mkdir -p -- "$(dirname -- "$output")"

if [[ "$mode" == photo ]]; then
  # Let about a second of frames pass so automatic exposure can settle.
  timeout 20s ffmpeg -hide_banner -nostdin -n "${input[@]}" \
    -vf 'select=gte(n\,30)' -frames:v 1 -update 1 "$output"
else
  timeout "$((10#$seconds + 10))s" ffmpeg -hide_banner -nostdin -n "${input[@]}" \
    -t "$seconds" -an -fps_mode passthrough -c:v ffv1 "$output"
fi
printf 'Saved: %s\n' "$output"
