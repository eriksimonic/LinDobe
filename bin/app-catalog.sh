# command | title | folder | executable | desktop categories | MIME types
ADOBE_APP_CATALOG="$LINDOBE_SRC/config/apps.txt"
ADOBE_PROGRAM_FILES="$WINEPREFIX/drive_c/Program Files/Adobe"

app_folder() {  # app_folder <folder> [program]: the newest year installed (that holds the program, when given)
  local folder="$1" program="${2:-}" candidate
  if [[ "$folder" == *'{year}' ]]; then
    folder="${folder%'{year}'}"
    local newest="${folder}2026"
    for candidate in "$ADOBE_PROGRAM_FILES/$folder"20[0-9][0-9]; do
      [ -d "$candidate" ] || continue
      [ -z "$program" ] || [ -f "$candidate/$program" ] || continue   # a year's folder left behind by an uninstall
      newest="${candidate##*/}"
    done
    folder="$newest"
  fi
  printf '%s\n' "$folder"
}

# Menu entries written by LinDobe 0.6 and earlier: named adobewine-*, running bin/adobewine or the AdobeWine Flatpak.
# Other programs' adobewine-* entries (a development checkout's own launcher, say) are not LinDobe's to replace.
old_lindobe_menu_entries() {
  local f
  for f in "${XDG_DATA_HOME:-$HOME/.local/share}"/applications/adobewine-*.desktop; do
    [ -f "$f" ] || continue
    grep -qE '^Exec=(.*[ /"])?adobewine[" ]|^Exec=.*io[.]github[.]le_birnes[.]AdobeWine' "$f" && printf '%s\n' "$f"
  done
  return 0
}

# aw_notify <title> <text> [stay]: a desktop notification, for launches from the menu (no terminal to read). At most five
# seconds: on a desktop without a notification service the answer can take a minute, and the app would wait for it.
aw_notify() {
  local urgency=normal hints='{}' ms=10000
  [ -z "${3:-}" ] || { urgency=critical; hints="{'urgency': <byte 2>}"; ms=0; }   # stays until it is closed
  # In the Flatpak, notify-send goes through the portal, where nothing stays.
  if command -v notify-send >/dev/null && ! [ $ms = 0 -a -e /.flatpak-info ]; then timeout 5 notify-send -a LinDobe -u $urgency -i dialog-warning "$1" "$2" 2>/dev/null
  elif command -v gdbus >/dev/null; then
    timeout 5 gdbus call --session --dest org.freedesktop.Notifications --object-path /org/freedesktop/Notifications \
      --method org.freedesktop.Notifications.Notify LinDobe 0 dialog-warning "$1" "$2" '[]' "$hints" $ms >/dev/null 2>&1
  fi
  return 0
}
