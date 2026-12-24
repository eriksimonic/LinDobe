# shellcheck shell=bash
# Segoe UI in the prefix. Adobe's interface library asks DirectWrite for that family and does not check the answer:
# without it Photoshop's menu bar crashes and the window stays blank and frozen (#197). Sourced by the launcher and
# by setup; needs WINEPREFIX and LINDOBE_SRC.

aw_font_file() {  # aw_font_file <dir> <name>: the font's path, whatever its case (copied from a Windows disk)
  find "$1" -maxdepth 1 -iname "$2" -print -quit 2>/dev/null
}

aw_has_segoe_ui() {  # the file is there and registered: DirectWrite lists only fonts named in the registry
  [ -n "$(aw_font_file "$WINEPREFIX/drive_c/windows/Fonts" segoeui.ttf)" ] &&
    grep -qiE '^"[^"]+"="([^"]*\\)?segoeui\.ttf"' "$WINEPREFIX/system.reg" 2>/dev/null
}

aw_copy_windows_fonts() {  # aw_copy_windows_fonts <dir>: keeps fonts already there, but not our stand-ins for these
  local dst="$WINEPREFIX/drive_c/windows/Fonts" f name
  for f in "$dst"/*.ttf; do
    name="${f##*/}"
    if [ -n "$(aw_font_file "$1" "$name")" ] && grep -qa 'Reserved Font Name Selawik' "$f" 2>/dev/null; then rm -f "$f"; fi
  done
  cp -n "$1"/*.[tToO][tT][fFcC] "$dst/" 2>/dev/null || true
}

aw_make_segoe_ui() {  # Segoe UI from Selawik, Microsoft's open metric-compatible font: LinDobe's copy or the system's.
  # It must really be named "Segoe UI": DirectWrite ignores FontSubstitutes.
  local fonts=("$LINDOBE_SRC"/fonts/selawik/*.ttf)
  [ -f "${fonts[0]}" ] || mapfile -t fonts < <(fc-list -f '%{file}\n' :family=Selawik 2>/dev/null)
  [ "${#fonts[@]}" -gt 0 ] &&
    python3 "$LINDOBE_SRC/scripts/selawik-as-segoe.py" "$WINEPREFIX/drive_c/windows/Fonts" "${fonts[@]}" >/dev/null
}
