#!/bin/bash
# lindobe mcp: connect AI assistants (Claude, Cursor, any MCP client) to the Adobe apps. docs/MCP.md
#   lindobe mcp setup [APP...]    get and build the community servers (default: every installed app that needs one)
#   lindobe mcp status            what is installed, set up and running
#   lindobe mcp serve [APP...]    the MCP server (your assistant runs this)
#   lindobe mcp watch [--all]     see live what your assistant does in the apps
#   lindobe mcp call APP TOOL [JSON]   one call from a terminal or a script
#   lindobe mcp run -- PROGRAM..  run another Windows-only Node MCP server through LinDobe
#   lindobe mcp uninstall         remove the servers and the bridges from the apps
# Run by bin/lindobe with its environment set.
set -uo pipefail
HERE=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
DATA="${XDG_DATA_HOME:-$HOME/.local/share}/lindobe/mcp"
export LINDOBE_BIN="$LINDOBE_SRC/bin/lindobe" WINEPREFIX
launcher="${LINDOBE_EXEC:-lindobe}"
sub="${1:-status}"; [ $# -gt 0 ] && shift

need_node() {
  command -v node >/dev/null && [ "$(node -p 'process.versions.node.split(".")[0]')" -ge 22 ] && return
  echo "This needs Node.js 22 or newer (package: nodejs). The Flatpak brings its own." >&2; exit 1
}
if [ ! -d "$WINEPREFIX/drive_c" ]; then echo "No LinDobe prefix yet: run lindobe setup" >&2; exit 1; fi
WUSER=$(for u in "$WINEPREFIX/drive_c/users"/*/; do u=$(basename "$u"); case "${u,,}" in public|default) ;; *) echo "$u"; break ;; esac; done)
ROAMING="$WINEPREFIX/drive_c/users/$WUSER/AppData/Roaming"
export LINDOBE_WINE_USER="$WUSER"
# the helper that sees and answers dialogs: built with the package; from a source checkout, on first use
if [ ! -f "$LINDOBE_SRC/lib/winlook.exe" ] && { [ ! -f "$LINDOBE_HOME/winlook.exe" ] || [ "$HERE/winlook.c" -nt "$LINDOBE_HOME/winlook.exe" ]; }; then
  x86_64-w64-mingw32-gcc -O2 -municode -o "$LINDOBE_HOME/winlook.exe" "$HERE/winlook.c" -lgdi32 2>/dev/null || true
fi
field() { node -e 'const s=require(process.argv[1])[process.argv[2]];const v=process.argv[3].split(".").reduce((o,k)=>o?.[k],s);if(Array.isArray(v))console.log(v.join("\n"));else if(v&&typeof v=="object")for(const[k,x]of Object.entries(v))console.log(k+"\t"+x);else if(v!==undefined)console.log(v)' "$HERE/servers.json" "$1" "$2"; }

fetch() {  # url rev dir
  rm -rf "${3:?}.new"; mkdir -p "$3.new"
  if command -v curl >/dev/null && curl -fsSL "$1/archive/$2.tar.gz" | tar -xz --strip-components=1 -C "$3.new"; then
    rm -rf "${3:?}"; mv "$3.new" "$3"
  else rm -rf "${3:?}.new"; echo "download failed: $1/archive/$2.tar.gz" >&2; return 1; fi
}
setup_app() {
  local app=$1 url rev stamp dir work log="$DATA/$1.log" line from to
  if [ -n "$(field "$app" own)" ]; then echo "$app: ready (LinDobe's own)"; return 0; fi
  if [ -n "$(field "$app" via)" ]; then
    MCP_SERVE_CMD="$launcher mcp serve aftereffects" "$LINDOBE_BIN" mcp aftereffects setup > "$log" 2>&1 && echo "$app: ready" && return 0
    tail -3 "$log" >&2; return 1
  fi
  url=$(field "$app" repo); rev=$(field "$app" rev); dir="$DATA/$app"; work="$dir/$(field "$app" dir)"
  # its revision and how LinDobe builds and adapts it: a change in either sets it up afresh
  stamp="$rev $(node -p 'require("crypto").createHash("sha256").update(JSON.stringify(require(process.argv[1])[process.argv[2]])).digest("hex").slice(0, 12)' "$HERE/servers.json" "$app")"
  if [ "$(cat "$dir/.lindobe-rev" 2>/dev/null)" != "$stamp" ]; then
    fetch "$url" "$rev" "$dir" || return 1
    node -e 'const fs=require("fs"),[f,a,w]=process.argv.slice(1);for(const e of require(f)[a].edit||[]){const p=w+"/"+e.file,s=fs.readFileSync(p,"utf8");if(!s.includes(e.find))throw Error("edit does not fit: "+p);fs.writeFileSync(p,s.replace(e.find,()=>e.replace))}' \
      "$HERE/servers.json" "$app" "$work" > "$log" 2>&1 || { echo "$app: could not adapt it, see $log" >&2; return 1; }
    # install scripts stay off: nothing from npm runs before the server itself does
    ( cd "$work" && { [ -z "$(field "$app" build)" ] || npm ci --ignore-scripts --no-audit --no-fund --loglevel=error; } &&
      while IFS= read -r line; do [ -z "$line" ] || bash -c "$line" || exit 1; done <<< "$(field "$app" build)" ) >> "$log" 2>&1
    [ -f "$work/$(field "$app" entry)" ] || { echo "$app: build failed, see $log" >&2; tail -3 "$log" >&2; return 1; }
    echo "$stamp" > "$dir/.lindobe-rev"
  fi
  while IFS=$'\t' read -r from to; do   # the part that runs inside the app
    [ -n "$from" ] || continue
    mkdir -p "$ROAMING/Adobe/CEP/extensions"; rm -rf "$ROAMING/Adobe/CEP/extensions/${to:?}"; cp -R "$work/$from" "$ROAMING/Adobe/CEP/extensions/$to"; cep=1
  done <<< "$(field "$app" cep)"
  while IFS=$'\t' read -r from to; do
    [ -n "$from" ] || continue
    mkdir -p "$(dirname "$ROAMING/$to")"; rm -rf "${ROAMING:?}/${to:?}"; cp -R "$work/$from" "$ROAMING/$to"
  done <<< "$(field "$app" copy)"
  while IFS=$'\t' read -r from to; do   # a folder both sides share, private to the user wherever the prefix is
    [ -n "$from" ] || continue
    mkdir -p -m 700 "$DATA/$from"; local tmp="$WINEPREFIX/drive_c/users/$WUSER/AppData/Local/Temp"; mkdir -p "$tmp"
    rm -rf "${tmp:?}/${to:?}"; ln -s "$DATA/$from" "$tmp/$to"
  done <<< "$(field "$app" private)"
  echo "$app: ready ($(basename "$(dirname "$url")")/$(basename "$url") ${rev:0:7}, $(field "$app" licence))"
}

case "$sub" in
  serve) need_node; exec node "$HERE/hub.mjs" serve "$@" ;;
  status) need_node; exec node "$HERE/hub.mjs" status "$@" ;;
  watch) need_node; exec node "$HERE/hub.mjs" watch "$@" ;;
  call) need_node; exec node "$HERE/hub.mjs" call "$@" ;;
  run) need_node; [ "${1:-}" = -- ] && shift
       [ $# -gt 0 ] || { echo "usage: lindobe mcp run -- node server.js   (or: npx some-mcp-server)" >&2; exit 2; }
       export NODE_OPTIONS="${NODE_OPTIONS:-} --import=$HERE/windows.mjs"; exec "$@" ;;
  setup)
    need_node; command -v npm >/dev/null || { echo "This needs npm" >&2; exit 1; }
    mkdir -p "$DATA"; cep=0; rc=0
    if [ $# -eq 0 ]; then mapfile -t list < <(node "$HERE/hub.mjs" status --json | node -e 'let s="";process.stdin.on("data",d=>s+=d).on("end",()=>JSON.parse(s).forEach(a=>console.log(a.app)))'); else list=("$@"); fi
    for a in "${list[@]}"; do
      [ -n "$(node -p "require('$HERE/servers.json')['${a//[^a-z]/}']?1:''")" ] || { echo "unknown app: $a" >&2; rc=1; continue; }
      setup_app "$a" || rc=1
    done
    if [ $cep = 1 ]; then   # Adobe apps load an unsigned panel only with this per-user switch, as on Windows
      for v in 9 10 11 12 13 14; do echo "[HKEY_CURRENT_USER\\Software\\Adobe\\CSXS.$v]"; echo '"PlayerDebugMode"="1"'; echo; done |
        { printf 'Windows Registry Editor Version 5.00\n\n'; cat; } > "$WINEPREFIX/drive_c/users/$WUSER/AppData/Local/Temp/lindobe-csxs.reg"
      "$LINDOBE_BIN" pipe regedit /S "C:\\users\\$WUSER\\AppData\\Local\\Temp\\lindobe-csxs.reg" || rc=1
      echo "Panels for Premiere/Audition installed; restart the app if it was open."
    fi
    read -ra words <<< "$launcher mcp serve"
    echo; echo "Add it to your assistant:"
    echo "  Claude Code:  claude mcp add adobe -- ${words[*]}"
    args=$(printf ', "%s"' "${words[@]:1}")
    echo "  JSON config:  { \"mcpServers\": { \"adobe\": { \"command\": \"${words[0]}\", \"args\": [${args#, }] } } }"
    exit $rc ;;
  uninstall)
    for a in premiere audition; do while IFS=$'\t' read -r _ to; do [ -n "$to" ] && rm -rf "$ROAMING/Adobe/CEP/extensions/${to:?}"; done <<< "$(field "$a" cep)"; done
    rm -rf "$ROAMING/Adobe/Lightroom/Modules/LightroomMCP.lrplugin" "${DATA:?}"
    echo "Removed the MCP servers and their panels. After Effects' agent: lindobe mcp aftereffects uninstall" ;;
  *) sed -n '2,10p' "$HERE/mcp.sh" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
