#!/usr/bin/env bash
# Save a series of PS Eye photos at regular intervals with FFmpeg.
set -euo pipefail

usage() {
  echo "Usage: bash examples/ffmpeg-timelapse.sh [COUNT] [INTERVAL_SECONDS] [NEW_DIRECTORY]"
  echo "Defaults: 12 photos, 5 seconds apart, in artifacts/captures/timelapse-TIMESTAMP/."
  echo "Set CAM to use another capture device. Press Ctrl+C to stop early."
}

case "${1:-}" in
  -h|--help) usage; exit 0 ;;
esac
[[ $# -le 3 ]] || { usage >&2; exit 2; }

count=${1:-12}
interval=${2:-5}
if [[ ! "$count" =~ ^[1-9][0-9]{0,3}$ ]]; then
  echo "Photo count must be a whole number from 1 to 9999." >&2
  exit 2
fi
if [[ ! "$interval" =~ ^[1-9][0-9]{0,3}$ ]] || (( interval > 3600 )); then
  echo "Interval must be a whole number from 1 to 3600 seconds." >&2
  exit 2
fi

cam=${CAM:-/dev/v4l/by-id/usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0}
if [[ ! -c "$cam" || ! -r "$cam" || ! -w "$cam" ]]; then
  echo "Camera missing or inaccessible: $cam. Check attachment and video group membership." >&2
  exit 1
fi
command -v ffmpeg >/dev/null || { echo "Install ffmpeg first." >&2; exit 1; }
cam=$(realpath -- "$cam")

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
output=${3:-$repo/artifacts/captures/timelapse-$(date +%Y%m%d-%H%M%S)}
mkdir -p -- "$(dirname -- "$output")"
# A new directory keeps each sequence separate and protects existing photos.
mkdir -- "$output"

(
  cd -- "$output"
  # Skip one second for exposure, then sample frames at the requested interval.
  timeout "$((count * interval + 15))s" ffmpeg -hide_banner -nostdin -n \
    -f v4l2 -input_format yuyv422 -video_size 320x240 -framerate 30 -i "$cam" \
    -vf "select=gte(n\,30),setpts=PTS-STARTPTS,fps=1/$interval" \
    -frames:v "$count" -start_number 1 frame-%05d.png
)
printf 'Saved photo sequence: %s\n' "$output"
