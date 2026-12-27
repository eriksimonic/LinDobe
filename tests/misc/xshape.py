#!/usr/bin/env python3
"""xshape.py DISPLAY: lists every visible top level window of an X screen with the rectangles of its bounding shape.

A window without a shape has one rectangle. A popup menu with round corners has more (patch 0350): open one, for example
with ownmarks.exe dark 10, and run this meanwhile. The user's session may need XAUTHORITY."""
import ctypes as C
import sys

IS_VIEWABLE = 2
SHAPE_BOUNDING = 0


class Rectangle(C.Structure):
    _fields_ = [('x', C.c_short), ('y', C.c_short), ('width', C.c_ushort), ('height', C.c_ushort)]


class Attributes(C.Structure):
    _fields_ = [(name, C.c_int) for name in ('x', 'y', 'width', 'height', 'border', 'depth')] + \
               [('visual', C.c_void_p), ('root', C.c_ulong)] + \
               [(name, C.c_int) for name in ('klass', 'bit_gravity', 'win_gravity', 'backing_store')] + \
               [('planes', C.c_ulong), ('pixel', C.c_ulong), ('save_under', C.c_int), ('colormap', C.c_ulong)] + \
               [(name, C.c_int) for name in ('map_installed', 'map_state')] + \
               [(name, C.c_long) for name in ('all_events', 'your_events', 'no_propagate')] + \
               [('override_redirect', C.c_int), ('screen', C.c_void_p)]


if len(sys.argv) != 2:
    sys.exit(__doc__)
x11, xext = C.CDLL('libX11.so.6'), C.CDLL('libXext.so.6')
x11.XOpenDisplay.restype = C.c_void_p
x11.XDefaultRootWindow.restype = C.c_ulong
xext.XShapeGetRectangles.restype = C.POINTER(Rectangle)

display = C.c_void_p(x11.XOpenDisplay(sys.argv[1].encode()))
if not display:
    sys.exit(f'no X screen {sys.argv[1]}')
root, parent, children, number = C.c_ulong(), C.c_ulong(), C.POINTER(C.c_ulong)(), C.c_uint()
x11.XQueryTree(display, C.c_ulong(x11.XDefaultRootWindow(display)), C.byref(root), C.byref(parent), C.byref(children),
               C.byref(number))
for i in range(number.value):
    window, attr, count, order = C.c_ulong(children[i]), Attributes(), C.c_int(), C.c_int()
    x11.XGetWindowAttributes(display, window, C.byref(attr))
    if attr.map_state != IS_VIEWABLE or attr.width < 20:
        continue
    shape = xext.XShapeGetRectangles(display, window, SHAPE_BOUNDING, C.byref(count), C.byref(order))
    first = [(shape[k].x, shape[k].y, shape[k].width, shape[k].height) for k in range(min(count.value, 4))]
    print(f'{window.value:#x} {attr.x},{attr.y} {attr.width}x{attr.height} depth {attr.depth}'
          f'{" unmanaged" if attr.override_redirect else ""}: {count.value} rectangles {first}')
