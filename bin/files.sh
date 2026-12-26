# shellcheck shell=bash
# The desktop's own file dialogs and file manager instead of Wine's (patches 0060a, 0060b, 0323 and 0324).
#   aw_files [MODE]          the command `lindobe files [desktop|wine]`
#   aw_files_new_installation   in setup: a new installation starts with the desktop's file manager and Wine's dialogs
# "desktop": Open and Save dialogs come from the desktop portal, and "Show in Explorer" opens the desktop's file manager.
# Both are freedesktop.org interfaces, so nothing here depends on GNOME, KDE or COSMIC. Without them Wine's own windows
# appear. "wine", also without the two registry values: always Wine's. scripts/setup-prefix.sh writes the marker
# .lindobe-files-new when it makes a prefix, so an existing installation changes only when its user picks another mode.
# The desktop's dialogs are for users who ask for them: KDE and COSMIC can't tie them to an X11 window, so a click beside
# the dialog puts it behind the program, which then looks frozen. Programs with own buttons in a dialog keep Wine's anyway.
# The settings are read each time, so running apps follow at once.

aw_files_new_installation() {
  [ -f "$WINEPREFIX/.lindobe-files-new" ] || return 0
  wine reg add 'HKCU\Software\Wine\Explorer' /v NativeFileManager /d y /f </dev/null >/dev/null || return 0
  rm -f "$WINEPREFIX/.lindobe-files-new"
}

aw_files() {
  local dialogs='HKCU\Software\Wine\X11 Driver' manager='HKCU\Software\Wine\Explorer' portal=auto shown=y
  case "${1:-}" in
    desktop|wine)
      [ "$1" = desktop ] || { portal=never; shown=n; }
      if ! wine reg add "$dialogs" /v FileDialogPortal /d "$portal" /f </dev/null >/dev/null ||
         ! wine reg add "$manager" /v NativeFileManager /d "$shown" /f </dev/null >/dev/null; then
        echo "The setting could not be saved." >&2; return 1
      fi ;;
    "") ;;
    *) echo "usage: lindobe files [desktop|wine]" >&2; return 2 ;;
  esac
  portal=$(wine reg query "$dialogs" /v FileDialogPortal </dev/null 2>/dev/null) || true
  shown=$(wine reg query "$manager" /v NativeFileManager </dev/null 2>/dev/null) || true
  case "$portal" in *REG_SZ*auto*|*REG_SZ*always*) portal="your desktop's" ;; *) portal="Wine's" ;; esac
  case "$shown" in *REG_SZ*[yY1]*) shown="your desktop's file manager" ;; *) shown="Wine's explorer" ;; esac
  echo "Open and Save dialogs: $portal. Show in Explorer: $shown."
}
