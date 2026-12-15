# shellcheck shell=bash
# The desktop's scale as X apps see it (Xft.dpi: 96 = 100%, 144 = 150%, 192 = 200%), kept between 96 and 288.
# Sourced by bin/lindobe and scripts/setup-prefix.sh. Prints nothing and fails when it cannot be read.
aw_desktop_dpi() {
  local d
  d=$(xrdb -query 2>/dev/null | awk '/^Xft\.dpi:/ {printf "%d", $2}') || true
  if [ -z "$d" ] && command -v python3 >/dev/null; then   # no xrdb (the Flatpak runtime): ask libX11 directly
    d=$(python3 - <<'PY' 2>/dev/null
import ctypes, ctypes.util, re
x = ctypes.CDLL(ctypes.util.find_library('X11') or 'libX11.so.6')
x.XOpenDisplay.restype = ctypes.c_void_p; x.XOpenDisplay.argtypes = [ctypes.c_char_p]
x.XResourceManagerString.restype = ctypes.c_char_p; x.XResourceManagerString.argtypes = [ctypes.c_void_p]
dpy = x.XOpenDisplay(None)
s = (x.XResourceManagerString(dpy) or b'').decode('utf-8', 'replace') if dpy else ''
m = re.search(r'^Xft\.dpi:\s*([0-9.]+)', s, re.M)
print(int(float(m.group(1))) if m else '')
PY
) || true
  fi
  case "$d" in ''|*[!0-9]*) return 1 ;; esac
  [ "$d" -lt 96 ] && d=96; [ "$d" -gt 288 ] && d=288
  echo "$d"
}

aw_prefix_dpi() {  # the scale the prefix has now (HKCU\Control Panel\Desktop LogPixels), read from user.reg
  local hex
  hex=$(awk '/^\[Control Panel\\\\Desktop\]/ {s = 1; next} /^\[/ {s = 0}
             s && /^"LogPixels"=dword:/ {sub(/.*dword:/, ""); print; exit}' "$WINEPREFIX/user.reg" 2>/dev/null)
  case "$hex" in ''|*[!0-9a-fA-F]*) return 1 ;; esac
  echo $(( 16#$hex ))
}

aw_prefix_wayland() {  # true when the prefix uses Wine's own Wayland driver (HKCU\Software\Wine\Drivers Graphics)
  awk '/^\[Software\\\\Wine\\\\Drivers\]/ {s = 1; next} /^\[/ {s = 0}
       s && /^"Graphics"="wayland"/ {f = 1} END {exit !f}' "$WINEPREFIX/user.reg" 2>/dev/null
}

# The scale apps draw at with Wine's Wayland driver: the next 50% step at or above the desktop's (120 -> 144,
# 134 -> 144, 168 -> 192). The driver (WINE_WAYLAND_SCALE_UP, bin/env.sh) hands windows to the compositor at
# that step and the compositor scales them down to the desktop's size, as macOS does: Adobe's UI has 100%,
# 150% and 200% layouts, and an in-between scale cut text in some dialogs.
aw_render_dpi() {
  if [ "$1" -le 96 ]; then echo "$1"; else echo $(( ($1 + 47) / 48 * 48 )); fi
}

aw_set_prefix_dpi() {
  wine reg add 'HKCU\Control Panel\Desktop' /v LogPixels /t REG_DWORD /d "$1" /f >/dev/null &&
  wine reg add 'HKLM\System\CurrentControlSet\Hardware Profiles\Current\Software\Fonts' /v LogPixels /t REG_DWORD /d "$1" /f >/dev/null
}
