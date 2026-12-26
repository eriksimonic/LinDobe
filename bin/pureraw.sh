# shellcheck shell=bash
# DxO PureRAW 6 (#212). Everything here reaches only PureRAWv6.exe and what it starts, also from Lightroom's plug-in.

# config/pureraw.reg, once per prefix and again when a new version of LinDobe changes it:
# - Qt draws with OpenGL and its web pages without the GPU (patch 0298)
# - Wine's stand-in replaces the library that looks for the Windows App Runtime package (patch 0312)
# - PureRAW uses the Microsoft C++ runtime in its own folder. Wine prefers its own copies, which lack a function that
#   PureRAW needs for processing, and with which its licence check without internet fails.
# "reg" and not "regedit", which always reports success; \\?\unix because a prefix can be without Z:.
aw_pureraw_settings() {
  local reg="$LINDOBE_SRC/config/pureraw.reg" stamp="$WINEPREFIX/.lindobe-pureraw" want
  [ -f "$WINEPREFIX/user.reg" ] || return 0
  want=$(cksum < "$reg") || return 0
  [ "$(cat "$stamp" 2>/dev/null)" != "$want" ] || return 0
  wine reg import "\\\\?\\unix$reg" </dev/null >/dev/null 2>&1 || return 0
  echo "$want" > "$stamp"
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
