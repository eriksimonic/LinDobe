# shellcheck shell=bash
# Camera Raw (Lightroom Classic, Photoshop) writes TempDisableGPU2 before it tests the graphics card and removes it when
# the test passed. After one failure, for example a start that was cut short, the file stays and every later start works
# without the card ("Special file 'TempDisableGPU2' found -- skipping GPU2" in the log).
#   aw_retry_gpu    before an app starts: remove the file, so that the card is tested again
# At most once a day for each app: if the test really crashes the app, the next start works without the card, as Adobe
# intended. LINDOBE_RETRY_GPU=0 leaves the file alone.

aw_retry_gpu() {
  [ "${LINDOBE_RETRY_GPU:-1}" != 0 ] || return 0
  local flag tried
  for flag in "$WINEPREFIX"/drive_c/users/*/AppData/Roaming/Adobe/CameraRaw/GPU/*/TempDisableGPU2; do
    [ -f "$flag" ] || continue
    tried="${flag%/*}/.lindobe-gpu-retry"
    if [ -n "$(find "$tried" -mmin -1440 2>/dev/null)" ]; then
      echo "The graphics card failed Adobe's test twice in a day: working without it until tomorrow."
      continue
    fi
    touch "$tried" && rm -f "$flag" && echo "Adobe had turned the graphics card off after a failed test. Trying it again."
  done
}
