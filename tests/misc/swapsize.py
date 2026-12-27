#!/usr/bin/env python3
# swapsize.py WINE EXE [CHANGES [MS]]: runs swapsize.exe and checks after each change that the picture reaches its edges
import os, subprocess, sys, time
from Xlib import X, display

d = display.Display()
root = d.screen().root


def find(window, depth=0):
    for child in window.query_tree().children:
        try:
            state, name = child.get_attributes().map_state, child.get_wm_name()
        except Exception:
            continue
        if state != X.IsViewable:
            continue
        if name == 'swapsize':
            return child
        inner = find(child, depth + 1) if depth < 2 else None
        if inner:
            return inner


def picture(window):
    size = window.get_geometry()
    data = window.get_image(0, 0, size.width, size.height, X.ZPixmap, 0xffffffff).data
    return size.width, size.height, data


args = sys.argv[1:]
numbers = [int(a) for a in args[2:] if a.isdigit()]
wait = (numbers[1] if len(numbers) > 1 else 400) / 1000 * 0.75
program = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=open(os.environ.get('ERR', '/dev/null'), 'w'), text=True)
window = None
right = wrong = 0
for line in program.stdout:
    if not line.startswith('change'):
        print(line.strip())
        continue
    number, width, height, color = line.split()[1:]
    width, height = int(width), int(height)
    time.sleep(wait)
    window = window or find(root)
    w, h, data = picture(window)
    # the child window's place: the first line that has the picture's colour, looked for from the upper left
    want = bytes.fromhex(color)[::-1]
    place = next(((x, y) for y in range(0, h, 2) for x in range(0, min(w, 200), 2)
                  if data[(y * w + x) * 4:(y * w + x) * 4 + 3] == want), None)
    if place:
        x0, y0 = place
        while x0 and data[(y0 * w + x0 - 1) * 4:(y0 * w + x0 - 1) * 4 + 3] == want: x0 -= 1
        while y0 and data[((y0 - 1) * w + x0) * 4:((y0 - 1) * w + x0) * 4 + 3] == want: y0 -= 1

        def at(x, y):
            i = ((y0 + y) * w + x0 + x) * 4
            return data[i:i + 3][::-1].hex()

        got = at(width - 14, height - 14), at(width - 4, height // 2), at(width // 2, height - 4)
    if place and got == (color, 'ffffff', 'ffffff'):
        right += 1
        continue
    wrong += 1
    if wrong <= 5:
        print(f'change {number} to {width}x{height}, {color}:',
              'inside {}, right edge {}, lower edge {}'.format(*got) if place else 'the colour is not on the screen')
print(f'{right} right, {wrong} wrong')
sys.exit(wrong > 0 or right == 0)
