# shellcheck shell=bash
# Light or dark dialogs, menus and title bars, following the desktop's setting (org.freedesktop.appearance, as set in
# GNOME, KDE and COSMIC). The colours are in config/dark-colors.reg and config/light-colors.reg.
#   aw_follow_theme          before each app start and in setup: apply the wanted colours when they changed
#   aw_theme [MODE]          the command `lindobe theme [auto|dark|light|keep|classic]`
# $WINEPREFIX/.lindobe-theme holds the mode; .lindobe-theme-applied the colours LinDobe wrote last, so colours that
# you change in winecfg stay until the desktop's setting changes. "keep": LinDobe never touches the colours.
# "classic", also without that file: the look from before 0.8.9. scripts/setup-prefix.sh writes "auto" when it makes a
# new installation, so an existing one changes only when its user picks another mode. The colour files also turn on the
# flat frames, menus and controls (ModernLook, patch 0311); .lindobe-theme-before.reg has the colours to go back to.
# "reg" and not "regedit", which always reports success; \\?\unix because a prefix can be without Z: (#219).

aw_desktop_theme() {  # prints dark, light, or nothing when the desktop doesn't say
  local out="" cmd=org.freedesktop.portal.Desktop path=/org/freedesktop/portal/desktop
  if command -v gdbus >/dev/null; then
    out=$(timeout 3 gdbus call --session --dest $cmd --object-path $path \
      --method org.freedesktop.portal.Settings.Read org.freedesktop.appearance color-scheme 2>/dev/null) || true
  elif command -v dbus-send >/dev/null; then
    out=$(timeout 3 dbus-send --session --print-reply=literal --dest=$cmd $path \
      org.freedesktop.portal.Settings.Read string:org.freedesktop.appearance string:color-scheme 2>/dev/null) || true
  fi
  # 1: dark, 2: light, 0: no preference, which is what GNOME says for light
  [[ "$out" =~ uint32[[:space:]]+([0-9]+) ]] || return 0
  if [ "${BASH_REMATCH[1]}" = 1 ]; then echo dark; else echo light; fi
}

aw_theme_mode() {
  local mode
  mode=$(cat "$WINEPREFIX/.lindobe-theme" 2>/dev/null) || true
  case "$mode" in auto|dark|light|keep) echo "$mode" ;; *) echo classic ;; esac
}

aw_follow_theme() {
  local want have before="$WINEPREFIX/.lindobe-theme-before.reg"
  [ -f "$WINEPREFIX/user.reg" ] || return 0
  want=$(aw_theme_mode)
  [ "$want" = keep ] && return 0
  have=$(cat "$WINEPREFIX/.lindobe-theme-applied" 2>/dev/null) || true
  [ "$want" = classic ] && [ -z "$have" ] && return 0
  [ "$want" = auto ] && want=$(aw_desktop_theme)
  # a new installation on a desktop that doesn't say: light, like "no preference"
  [ -n "$want" ] || want=${have:-light}
  [ "$want" = "$have" ] && return 0
  # running programs would end up with half of the old colours
  [ "${1:-}" = setup ] || [ "$(aw_server_state)" = none ] || return 0
  if [ "$want" = classic ]; then
    wine reg delete 'HKCU\Software\Wine\LinDobe' /v ModernLook /f </dev/null >/dev/null 2>&1 || true
    if [ -s "$before" ]; then
      wine reg import "\\\\?\\unix$before" </dev/null >/dev/null 2>&1 || return 0
    fi
    rm -f "$WINEPREFIX/.lindobe-theme-applied" "$before"
    echo "Dialogs and menus look as before. The new look: lindobe theme auto|dark|light"
    return 0
  fi
  if [ -z "$have" ]; then
    if wine reg query 'HKCU\Control Panel\Colors' </dev/null >/dev/null 2>&1; then
      wine reg export 'HKCU\Control Panel\Colors' "\\\\?\\unix$before" /y </dev/null >/dev/null 2>&1 || return 0
    else  # no colours of its own: going back means removing ours
      printf 'REGEDIT4\r\n\r\n[-HKEY_CURRENT_USER\\Control Panel\\Colors]\r\n' > "$before"
    fi
  fi
  wine reg import "\\\\?\\unix$LINDOBE_SRC/config/$want-colors.reg" </dev/null >/dev/null 2>&1 || return 0
  echo "$want" > "$WINEPREFIX/.lindobe-theme-applied"
  echo "Dialogs and menus: $want colours. Change this with: lindobe theme auto|dark|light|keep|classic"
}

aw_theme() {
  local have
  case "${1:-}" in
    auto|dark|light|keep|classic)
      echo "$1" > "$WINEPREFIX/.lindobe-theme"
      aw_follow_theme ;;
    "") ;;
    *) echo "usage: lindobe theme [auto|dark|light|keep|classic]" >&2; return 2 ;;
  esac
  have=$(cat "$WINEPREFIX/.lindobe-theme-applied" 2>/dev/null) || true
  echo "Theme: $(aw_theme_mode), colours now: ${have:-as they were}"
  case "$(aw_theme_mode)" in
    keep|"$have") ;;
    classic) [ -z "$have" ] || echo "The change waits until all apps are closed (lindobe off)." ;;
    auto)
      [ "$(aw_desktop_theme)" = "$have" ] ||
        echo "auto follows the desktop at the next start, when no app is running." ;;
    *) echo "The change waits until all apps are closed (lindobe off)." ;;
  esac
}
