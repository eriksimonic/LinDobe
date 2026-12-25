# shellcheck shell=bash
# DxO PureRAW 6 (#212). Everything here reaches only PureRAWv6.exe and what it starts, also from Lightroom's plug-in.

# config/pureraw.reg, once per prefix: Qt draws with OpenGL and its web pages without the GPU (patch 0298), and Wine's
# stand-in replaces the library that looks for the Windows App Runtime package (patch 0312).
aw_pureraw_settings() {
  [ -f "$WINEPREFIX/user.reg" ] && [ ! -e "$WINEPREFIX/.lindobe-pureraw" ] || return 0
  wine regedit /S "Z:$LINDOBE_SRC/config/pureraw.reg" </dev/null >/dev/null 2>&1 || return 0
  touch "$WINEPREFIX/.lindobe-pureraw"
}

# PureRAW shows "Trial version" with a valid licence unless it starts in its own folder, as its Windows shortcut does.
# Without asking Wine (winepath): as the first Wine program its services would keep the $(...) open and the start hangs.
aw_pureraw_folder() {  # aw_pureraw_folder PROGRAM: prints the folder to start PureRAW in, nothing for other programs
  local program="${1//\\//}" drive
  [[ "${program,,}" = */purerawv[0-9]*.exe ]] || return 0
  if [[ "$program" = [A-Za-z]:/* ]]; then
    drive=${program:0:1}
    program="$WINEPREFIX/dosdevices/${drive,,}:${program:2}"
  fi
  [ ! -d "${program%/*}" ] || printf '%s\n' "${program%/*}"
}
