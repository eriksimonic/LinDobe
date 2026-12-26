# linkdir.ps1: makes the links for linkdir.exe on Windows and runs it, once with junctions and once with symbolic links
$exe = Join-Path $PSScriptRoot 'linkdir.exe'
# 'SymbolicLink' works too, with administrator rights
foreach ($k in 'Junction') {
  $d = Join-Path $PSScriptRoot "linkdir-$k"
  cmd /c "rmdir /s /q `"$d`"" 2>$null
  New-Item -ItemType Directory $d, "$d\t_empty", "$d\t_full", "$d\t_dead", "$d\t_move", "$d\t_shell", "$d\t_tree", "$d\tree" | Out-Null
  foreach ($n in 't_full\a.txt', 't_shell\a.txt', 't_tree\a.txt', 't_move\b.txt') { 'x' | Set-Content "$d\$n" }; 'x' | Set-Content "$d\t_file.txt"
  foreach ($n in 'empty', 'full', 'dead', 'move', 'shell') { New-Item -ItemType $k "$d\$n" -Target "$d\t_$n" -ErrorAction SilentlyContinue | Out-Null }
  New-Item -ItemType $k "$d\tree\sub" -Target "$d\t_tree" -ErrorAction SilentlyContinue | Out-Null
  New-Item -ItemType SymbolicLink "$d\file" -Target "$d\t_file.txt" -ErrorAction SilentlyContinue | Out-Null
  cmd /c "rmdir `"$d\t_dead`""
  "== $k"
  & $exe $d
  cmd /c "rmdir /s /q `"$d`"" 2>$null
}
