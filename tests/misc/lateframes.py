#!/usr/bin/env python3
"""lateframes.py WINE EXE [ARGS]: runs lateframes.exe and checks shortly before each next frame that the screen shows the last one.
LOOK=0.75: when to look, as a part of the time between two frames. ERR=FILE: Wine's messages. Needs python-xlib and an X screen."""
import os, subprocess, sys, time
from Xlib import X, display

root = display.Display().screen().root
title = os.environ.get('LATEFRAMES', 'lateframes')


def find(window, depth=0):
    for child in window.query_tree().children:
        try:
            state, name = child.get_attributes().map_state, child.get_wm_name()
        except Exception:
            continue
        if state != X.IsViewable:
            continue
        if name == title:
            return child
        inner = find(child, depth + 1) if depth < 2 else None
        if inner:
            return inner


def pixel(window):
    return window.get_image(160, 160, 1, 1, X.ZPixmap, 0xffffffff).data[2::-1].hex()


args = sys.argv[1:]
numbers = [int(a) for a in args[2:] if a.isdigit()]
wait = (numbers[1] if len(numbers) > 1 else 400) / 1000 * float(os.environ.get('LOOK', 0.75))
program = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=open(os.environ.get('ERR', '/dev/null'), 'w'), text=True)
window, seen = None, []
for line in program.stdout:
    if not line.startswith('frame'):
        print(line.strip())
        continue
    want = line.split()[2]
    time.sleep(wait)
    window = window or find(root)
    got = pixel(window) if window else 'no window'
    seen.append(got == want)
    if got != want:
        print(f'{line.split()[1]}: {got} on the screen, {want} presented')
print(f'{sum(seen)} right, {len(seen) - sum(seen)} wrong')
sys.exit(not seen or not all(seen))
