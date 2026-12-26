# shellcheck shell=bash
# Drive letters for the disks mounted under /media, /run/media and /mnt (#171): a work partition (NTFS, exFAT,
# FAT32, ext4, HFS+, anything Linux mounts) appears in the Adobe apps' Open and Save dialogs as D:, E:, ...
# Wine only gives letters to C: and Z: (the whole Linux file system), so these disks were reachable only
# through Z:\media\... Runs before each app start and in setup; Wine sees new letters at once.
#   aw_map_drives            add letters for new mounts (prints one line per new letter)
#   aw_list_drives           print every drive letter of the prefix and where it points
#   aw_win_path FILE         print the Windows path of a file
# Letters LinDobe made are listed in $WINEPREFIX/.lindobe-drives, so it never touches a letter made by the user
# or by winecfg. A disk that is unplugged keeps its letter (the link waits for it; files opened from it keep
# their path); the letter is reused only when every other one is taken.
# Off: `lindobe drives off` (creates $WINEPREFIX/.lindobe-drives-off), on again with `lindobe drives on`.

aw_drive_mounts() {  # mount points under /media, /run/media, /mnt that can be read, one per line
  local _id _parent _dev root mnt _rest
  while read -r _id _parent _dev root mnt _rest; do
    mnt=$(printf '%b' "${mnt//\\/\\0}")               # /proc/self/mountinfo writes a space as \040
    case "$mnt" in /media/?*|/run/media/?*|/mnt|/mnt/?*) ;; *) continue ;; esac
    # Flatpak shows the host's /mnt folder as a mount of its own, whether a disk is mounted there or not. For a
    # plain folder the mounted part of its file system is ".../mnt"; for a disk it is "/" (or a subvolume).
    if [ "$mnt" = /mnt ] && [[ "$root" = */mnt ]] && [ -e "${AW_FLATPAK_INFO:-/.flatpak-info}" ]; then continue; fi
    case "$mnt" in /media/"$USER"|/run/media/"$USER") continue ;; esac   # the folder that holds the disks
    case "$WINEPREFIX/" in "$mnt"/*) continue ;; esac  # the prefix itself lives on this disk: C: already covers it
    [ -d "$mnt" ] && [ -r "$mnt" ] && [ -x "$mnt" ] && printf '%s\n' "$mnt"
  done < "${AW_MOUNTINFO:-/proc/self/mountinfo}" | sort -u
}

aw_map_drives() {
  local dd="$WINEPREFIX/dosdevices" state="$WINEPREFIX/.lindobe-drives" mnt l t found
  [ -d "$dd" ] || return 0
  [ -e "$WINEPREFIX/.lindobe-drives-off" ] && return 0
  touch "$state" 2>/dev/null || return 0
  while IFS= read -r mnt; do
    found=
    for l in "$dd"/?:; do                               # already has a letter (ours, the user's, or winecfg's)
      [ -L "$l" ] || continue
      t=$(readlink "$l"); [ "${t%/}" = "$mnt" ] && { found=1; break; }
    done
    [ -n "$found" ] && continue
    l=
    for c in d e f g h i j k l m n o p q r s t u v w x y; do
      [ -e "$dd/$c:" ] || [ -L "$dd/$c:" ] || { l=$c; break; }
    done
    if [ -z "$l" ]; then                                 # all taken: reuse one of ours whose disk is not mounted
      while IFS='|' read -r c t; do
        [ -L "$dd/$c:" ] && [ "$(readlink "$dd/$c:")" = "$t" ] || continue
        aw_drive_mounts | grep -qxF "$t" && continue
        rm -f "$dd/$c:"; l=$c; break
      done < "$state"
      [ -n "$l" ] || return 0
    fi
    ln -s "$mnt" "$dd/$l:" || continue
    # grep finds nothing for the first letter, which is no error (setup-prefix.sh runs with set -e)
    { grep -v "^$l|" "$state" || true; } > "$state.new" 2>/dev/null; printf '%s|%s\n' "$l" "$mnt" >> "$state.new"
    mv -f "$state.new" "$state"
    echo "Drive ${l^^}: is now $mnt"
  done < <(aw_drive_mounts)
}

aw_list_drives() {
  local dd="$WINEPREFIX/dosdevices" l t tag mounts
  mounts=$(aw_drive_mounts)
  for l in "$dd"/?:; do
    [ -L "$l" ] || continue
    t=$(readlink "$l"); tag=
    [[ "$t" = /* ]] || t="$(cd "$dd" && realpath -m "$t")"
    if grep -qx "${l##*/}" <(cut -d'|' -f1 "$WINEPREFIX/.lindobe-drives" 2>/dev/null | sed 's/$/:/'); then
      tag=" (added by LinDobe)"
      grep -qxF "$t" <<<"$mounts" || tag="$tag (not mounted now)"
    fi
    printf '%s  %s%s\n' "$(echo "${l##*/}" | tr a-z A-Z)" "$t" "$tag"
  done
}

# Through Z:, as always. A prefix can be without Z: (#219): then through the drive that has the file, else as
# \\?\unix\..., which Wine understands without any drive.
aw_win_path() {
  local dd="$WINEPREFIX/dosdevices" f l t best="" drive='\\?\unix'
  f=$(realpath "$1")
  if [ "$(readlink "$dd/z:")" = / ]; then drive=Z:
  else
    for l in "$dd"/?:; do
      t=$(realpath -e "$l" 2>/dev/null) || continue
      t=${t%/}
      [[ "$f" = "$t"/* ]] && [ "${#t}" -ge "${#best}" ] || continue
      best=$t drive=${l##*/}; drive=${drive^}
    done
  fi
  f=${f#"$best"}
  printf '%s\n' "$drive${f//\//\\}"
}
