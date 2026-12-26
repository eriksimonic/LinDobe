#!/bin/sh
# linkdir.sh: makes the links for linkdir.exe on Linux and runs it with the wine in PATH and the prefix in WINEPREFIX
exe=$(dirname "$(realpath "$0")")/linkdir.exe; d=$(mktemp -d /tmp/linkdir.XXXXXX) || exit 1; cd "$d" || exit 1
mkdir t_empty t_full t_dead t_move t_shell t_tree tree; for f in t_full/a t_shell/a t_tree/a t_move/b t_file; do echo x > $f.txt; done
for n in empty full dead move shell; do ln -s "$d/t_$n" $n; done; ln -s "$d/t_tree" tree/sub; ln -s "$d/t_file.txt" file; rmdir t_dead
wine "$exe" "$(winepath -w "$d")"; echo; find . -printf '%y %P %l\n' | sort -k2; echo "left in $d"
