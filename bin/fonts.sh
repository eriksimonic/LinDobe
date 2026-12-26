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

aw_fix_flatpak_fonts() {  # fonts registered by the Flatpak: their path is in its sandbox, so outside it DirectWrite can't
  # load them, and Creative Cloud (Chromium) crashed for want of Tahoma. The Fonts keys get the plain file name, the
  # font is in C:\windows\Fonts. Wine makes the External Fonts values itself where it needs them. Usually one grep.
  [ -e /.flatpak-info ] && return 0
  local pattern='\\\\app\\\\(adobewine|lindobe)\\\\runtime\\\\share\\\\wine\\\\fonts\\\\' file section line name data key n=0
  local -a lines
  grep -qsE "$pattern" "$WINEPREFIX/system.reg" "$WINEPREFIX/user.reg" || return 0
  for file in system.reg user.reg; do
    [ -f "$WINEPREFIX/$file" ] || continue
    mapfile -t lines < <(grep -E "^\[|$pattern" "$WINEPREFIX/$file")
    section=
    for line in "${lines[@]}"; do
      case "$line" in '['*) section=${line#\[}; section=${section%%\]*}; continue ;; esac
      [[ $line == \"*\"=\"*\" ]] || continue
      name=${line#\"}; name=${name%%\"=\"*}; data=${line%\"}; data=${data##*\\}
      case "$section" in
        'Software\\Wine\\Fonts\\External Fonts')
          wine reg delete 'HKCU\Software\Wine\Fonts\External Fonts' /v "$name" /f </dev/null >/dev/null 2>&1 || continue ;;
        'Software\\Microsoft\\Windows\\CurrentVersion\\Fonts'|'Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts')
          [ -n "$(aw_font_file "$WINEPREFIX/drive_c/windows/Fonts" "$data")" ] || continue
          key=${section//\\\\/\\}
          wine reg add "HKLM\\$key" /v "$name" /t REG_SZ /d "$data" /f </dev/null >/dev/null 2>&1 || continue ;;
        *) continue ;;
      esac
      n=$((n + 1))
    done
  done
  [ "$n" = 0 ] || echo "Fonts: repaired $n entries that pointed into the Flatpak"
}
