# shellcheck shell=bash
# LinDobe's build of DXVK's Direct3D 11 in the prefix follows the package.
#   aw_follow_dxvk    before an app starts: replace the prefix's d3d11.dll when it is another build of LinDobe's
# `lindobe setup` copies the file into the prefix. LinDobe's window does that once after an update, but whoever starts the apps
# from the menu kept the old file, and with it the faults that the update had repaired. A DXVK that you put there yourself
# stays: only LinDobe's build knows DXVK_SWAPCHAIN_LIMIT. d3d11.dll and dxgi.dll have to be of the same version, so a new
# version of DXVK waits for setup, which brings both. Running apps keep the file that they opened.

aw_follow_dxvk() {
  local new="$LINDOBE_HOME/deps/adobewine-gpu/x64" windows="$WINEPREFIX/drive_c/windows/system32" old version
  [ -f "$new/d3d12core.dll" ] || new="$LINDOBE_SRC/lib/adobewine-gpu/x64"  # built by the package, as in setup
  new="$new/d3d11.dll" old="$windows/d3d11.dll"
  [ -f "$new" ] && [ -f "$old" ] && [ -f "$windows/dxgi.dll" ] && ! cmp -s "$new" "$old" || return 0
  grep -qa DXVK_SWAPCHAIN_LIMIT "$old" || return 0
  version=$(grep -aoE 'v[0-9]+(\.[0-9]+)+\+' "$new" | head -1) || true     # "v3.1.1+": + for a build with patches
  [ -n "$version" ] && grep -qaF "${version%+}" "$windows/dxgi.dll" || return 0
  if cp "$new" "$old.new" && mv -f "$old.new" "$old"; then echo "Renewed DXVK's Direct3D 11 in your LinDobe prefix."; fi
  return 0
}
