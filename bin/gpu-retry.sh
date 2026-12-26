# shellcheck shell=bash
# Camera Raw (Lightroom Classic, Photoshop) writes TempDisableGPU2 and TempDisableGPU3 before it sets up the graphics card
# for the screen and for image processing, and removes them when that worked. After one failure, for example a start that
# was cut short, the file stays and every later start works without the card ("Special file 'TempDisableGPU2' found --
# skipping GPU2" in the log).
#   aw_retry_gpu    before an app starts: remove the files, so that the card is tried again
# Once for each failure: if the card fails again right after that, it really crashes the app. Then the files stay, as Adobe
# intended, until the next version of LinDobe. LINDOBE_RETRY_GPU=0 always leaves them, LINDOBE_RETRY_GPU=1 always tries.

aw_retry_gpu() {
  [ "${LINDOBE_RETRY_GPU:-}" != 0 ] || return 0
  local folder tried version flags
  version=$(cat "$LINDOBE_SRC/VERSION" 2>/dev/null) || version=development
  for folder in "$WINEPREFIX"/drive_c/users/*/AppData/Roaming/Adobe/CameraRaw/GPU/*/; do
    tried="$folder.lindobe-gpu-retry"; flags=()
    [ ! -f "${folder}TempDisableGPU2" ] || flags+=("${folder}TempDisableGPU2")
    [ ! -f "${folder}TempDisableGPU3" ] || flags+=("${folder}TempDisableGPU3")
    if [ "${#flags[@]}" = 0 ]; then  # the card works: a later failure gets a new try
      [ ! -f "$tried" ] || rm -f "$tried"
    elif [ "${LINDOBE_RETRY_GPU:-}" != 1 ] && [ "$(cat "$tried" 2>/dev/null)" = "$version" ]; then
      echo "The graphics card failed Adobe's test twice in a row: $(basename "$folder") works without it. LINDOBE_RETRY_GPU=1 tries it again."
    elif echo "$version" 2>/dev/null >"$tried" && rm -f "${flags[@]}"; then
      echo "Adobe had turned the graphics card off after a failed test. Trying it again."
    fi
  done
  return 0
}
