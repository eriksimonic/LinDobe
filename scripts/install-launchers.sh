#!/usr/bin/env bash
# Add the installed Adobe apps to your desktop's application menu (any freedesktop desktop:
# KDE, GNOME, Xfce, ...). Remove them again with --remove. --refresh, which the launcher runs after an update that brings new
# file types, only registers those: it adds no app and leaves the rest of your entries as it is.
set -euo pipefail
source "$(cd "$(dirname "$0")/.." && pwd)/bin/env.sh"
source "$LINDOBE_SRC/bin/app-catalog.sh"
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ICONS="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/256x256/apps"
MIME="${XDG_DATA_HOME:-$HOME/.local/share}/mime"
# Entries of LinDobe 0.6 and earlier (named adobewine-*) are replaced, so no app is listed twice.
old=$(old_lindobe_menu_entries)
while IFS= read -r f; do
  [ -n "$f" ] && rm -f "$f" "$ICONS/$(basename "${f%.desktop}").png"
done <<<"$old"
[ -n "$old" ] && rm -f "$MIME/packages/adobewine.xml"
if [ "${1:-}" = --remove ]; then
  rm -f "$APPS"/lindobe-*.desktop "$ICONS"/lindobe-*.png
  if [ -f "$MIME/packages/lindobe.xml" ]; then
    rm -f "$MIME/packages/lindobe.xml"
    update-mime-database "$MIME"
  fi
  update-desktop-database "$APPS" 2>/dev/null || true
  echo "launchers removed"; exit 0
fi
# What the menu entries run: this checkout's launcher, or the Flatpak's ("flatpak run --command=lindobe <id>").
EXEC="${LINDOBE_EXEC:-$LINDOBE_SRC/bin/lindobe}"
REFRESH=
if [ "${1:-}" = --refresh ]; then
  grep -qxF "Exec=$EXEC off" "$APPS/lindobe-off.desktop" 2>/dev/null || exit 0   # no entries, or another LinDobe's
  REFRESH=1
  types() { grep -o 'mime-type type="[^"]*"' "$1" 2>/dev/null | cut -d'"' -f2 | sort || true; }
  NEW_TYPES=" $(comm -13 <(types "$MIME/packages/lindobe.xml") <(types "$LINDOBE_SRC/config/lindobe.xml") | paste -sd ' ') "
fi
mkdir -p "$APPS" "$ICONS"
mkdir -p "$MIME/packages"
install -m644 "$LINDOBE_SRC/config/lindobe.xml" "$MIME/packages/lindobe.xml"
update-mime-database "$MIME"
desktop_arg() {
  local arg="$1"
  arg="${arg//\\/\\\\}"
  arg="${arg//\"/\\\"}"
  arg="${arg//\`/\\\`}"
  arg="${arg//\$/\\$}"
  arg="${arg//\\/\\\\}"
  arg="${arg//%/%%}"
  arg="${arg//$'\n'/\\n}"
  arg="${arg//$'\r'/\\r}"
  arg="${arg//$'\t'/\\t}"
  printf '"%s"' "$arg"
}
icon() {  # icon <name> <exe>: default icon group, retaining color depth and alpha
  python3 "$LINDOBE_SRC/scripts/extract-app-icon.py" "$2" "$ICONS/lindobe-$1.png" || true
}
entry() {  # entry <name> <title> <categories> <mime> <wmclass> <exe>
  [ -f "$6" ] || return 0
  if [ -n "$REFRESH" ]; then
    local type file="$APPS/lindobe-$1.desktop"
    [ -f "$file" ] || return 0
    for type in ${4//;/ }; do
      [[ "$NEW_TYPES" == *" $type "* ]] || continue
      sed -i -e "s|^MimeType=;*$|MimeType=$type;|;t" -e "s|^\\(MimeType=.*[^;]\\);*$|\\1;$type;|" "$file"
    done
    return 0
  fi
  icon "$1" "$6"
  cat > "$APPS/lindobe-$1.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$2 (LinDobe)
Comment=$2 through the LinDobe Wine build
Exec=$EXEC $1 %F
Icon=lindobe-$1
Terminal=false
Categories=$3
MimeType=$4
StartupWMClass=$5
EOF
  echo "added $2"
}
while IFS='|' read -r command title folder exe categories mime; do
  wmclass="${exe##*/}"
  entry "$command" "$title" "$categories" "$mime" "${wmclass,,}" "$ADOBE_PROGRAM_FILES/$(app_folder "$folder")/$exe"
done < "$ADOBE_APP_CATALOG"
# Plug-in packages (.ccx, .zxp): a double-click asks, then installs (scripts/plugin.py). Not in the menu, since it needs a file.
[ -n "$REFRESH" ] && [[ "$NEW_TYPES" != *" application/x-adobe-plugin "* ]] ||
cat > "$APPS/lindobe-plugin.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Install an Adobe plug-in (LinDobe)
Exec=$EXEC plugin %F
Icon=package-x-generic
Terminal=false
Categories=Utility;
NoDisplay=true
MimeType=application/x-adobe-plugin;
StartupWMClass=ask.exe
EOF
[ -z "$REFRESH" ] || { update-desktop-database "$APPS" 2>/dev/null || true; exit 0; }
cat > "$APPS/lindobe-off.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Stop all Adobe apps (LinDobe)
Exec=$EXEC off
Icon=process-stop
Terminal=false
Categories=Utility;
EOF
# Register before Product Manager is installed, so a later browser login needs no manual association.
PM_EXEC="${LINDOBE_EXEC:-$(desktop_arg "$LINDOBE_SRC/bin/lindobe")}"
PM_EXE="$WINEPREFIX/drive_c/Program Files/Mister Horse Product Manager/ProductManager.exe"
PM_NODISPLAY=true
if [ -f "$PM_EXE" ]; then PM_NODISPLAY=false; fi
cat > "$APPS/lindobe-misterhorse.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Mister Horse Product Manager (LinDobe)
Exec=env $(desktop_arg "WINEPREFIX=$WINEPREFIX") $(desktop_arg "LINDOBE_HOME=$LINDOBE_HOME") $PM_EXEC run $(desktop_arg "$PM_EXE") %u
Icon=application-x-executable
Terminal=false
Categories=Utility;
NoDisplay=$PM_NODISPLAY
MimeType=x-scheme-handler/misterhorsepm;
StartupWMClass=productmanager.exe
EOF
update-desktop-database "$APPS" 2>/dev/null || true
echo "launchers installed in $APPS"
