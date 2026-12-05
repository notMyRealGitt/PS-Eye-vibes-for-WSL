#!/usr/bin/env bash
# Preview the PS Eye or record a VP8 WebM clip with GStreamer.
set -euo pipefail

usage() {
  echo "Usage: bash examples/gstreamer.sh preview | record [FILE.webm] [SECONDS]"
  echo "Defaults: a timestamped file in artifacts/captures/, 10 seconds of video."
  echo "Set CAM to use another capture device. Stop preview with Ctrl+C."
}

mode=${1:-help}
case "$mode" in
  help|-h|--help) usage; exit 0 ;;
  preview) [[ $# -eq 1 ]] || { usage >&2; exit 2; } ;;
  record) [[ $# -le 3 ]] || { usage >&2; exit 2; } ;;
  *) usage >&2; exit 2 ;;
esac

seconds=${3:-10}
if [[ "$mode" == record && ! "$seconds" =~ ^[1-9][0-9]{0,4}$ ]]; then
  echo "Recording length must be a whole number from 1 to 99999 seconds." >&2
  exit 2
fi
command -v gst-launch-1.0 >/dev/null || { echo "Install GStreamer first; see examples/README.md." >&2; exit 1; }

cam=${CAM:-/dev/v4l/by-id/usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0}
if [[ ! -c "$cam" || ! -r "$cam" || ! -w "$cam" ]]; then
  echo "Camera missing or inaccessible: $cam. Check attachment and video group membership." >&2
  exit 1
fi

source=(v4l2src "device=$cam" do-timestamp=true)
caps='video/x-raw,format=YUY2,width=320,height=240,framerate=30/1'
if [[ "$mode" == preview ]]; then
  # Drop queued preview frames if drawing falls behind. ximagesink uses WSLg's X11 display.
  exec gst-launch-1.0 -e "${source[@]}" ! "$caps" \
    ! queue max-size-buffers=2 leaky=downstream ! videoconvert ! ximagesink sync=false
fi

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
output=${2:-$repo/artifacts/captures/gstreamer-$(date +%Y%m%d-%H%M%S).webm}
mkdir -p -- "$(dirname -- "$output")"
# Open the output exclusively; fdsink writes to this inherited file descriptor.
set -o noclobber
exec 3>"$output"

# A finite source sends EOS so webmmux can finish the file. -e also handles Ctrl+C.
timeout --signal=INT --kill-after=5s "$((10#$seconds + 15))s" \
  gst-launch-1.0 -e "${source[@]}" "num-buffers=$((10#$seconds * 30))" ! "$caps" \
    ! videoconvert ! video/x-raw,format=I420 \
    ! vp8enc deadline=1 target-bitrate=1000000 ! webmmux ! fdsink fd=3 sync=false
exec 3>&-
printf 'Saved: %s\n' "$output"
