#!/usr/bin/env python3
"""The part of handover.c that needs a window outside of Wine: a file manager has the keyboard, and the user opens a file there
although the app is open already. Needs a window manager, python-xlib, wine in PATH: python3 handover.py [handover.exe]"""
import os, subprocess, sys, time
from Xlib import X, display, protocol

EXE = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'handover.exe')
d = display.Display(); root = d.screen().root; fails = 0


def atom(name): return d.intern_atom(name)


def active():
    """The class of the active window."""
    d.sync(); p = root.get_full_property(atom('_NET_ACTIVE_WINDOW'), X.AnyPropertyType)
    try: return (d.create_resource_object('window', p.value[0]).get_wm_class() or ('', ''))[0] if p and p.value[0] else ''
    except Exception: return ''


def front(window):
    root.send_event(protocol.event.ClientMessage(window=window, client_type=atom('_NET_ACTIVE_WINDOW'), data=(32, [2, 0, 0, 0, 0])),
                    event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask); d.sync()


def wait(name, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if active() == name: return True
        time.sleep(.05)
    return False


def check(ok, text):
    global fails
    print('ok  :' if ok else 'FAIL:', text, flush=True); fails += not ok


def wine(*args): return subprocess.Popen(['wine', EXE, *args], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


outside = root.create_window(100, 400, 400, 200, 0, d.screen().root_depth, background_pixel=d.screen().white_pixel, event_mask=X.StructureNotifyMask)
outside.set_wm_name('outside'); outside.set_wm_class('outside', 'outside'); outside.map(); d.sync()
APP = os.path.basename(EXE)
for args, title in (((), 'the user has opened the app'), (('mid',), 'another Windows program has opened the app')):
    print('--', title, flush=True)
    wine(*args, 'running'); check(wait(APP, 30), 'the app starts and is in front')
    for way in ('direct', 'allow', 'allowany', 'copydata', 'dde', 'nothing'):
        time.sleep(.5); front(outside); wait('outside', 3); time.sleep(.5)
        if active() != 'outside': check(False, 'our own window is not in front')
        wine('second', way).wait(); came = wait(APP, 1.5)
        may = not args or way not in ('nothing', 'copydata')
        check(came == may, f'second start, {way}: ' + ('the app comes to the front' if may else 'nothing changes'))
    subprocess.run(['wine', EXE, 'quit']); time.sleep(1)
for helper, title in ((None, 'by itself'), (['wine', 'cmd.exe', '/c', 'exit'], 'by itself while a program without windows runs')):
    print('-- the app wants to come to the front', title, flush=True)
    wine('running', '1500'); check(wait(APP, 30), 'the app starts and is in front')
    time.sleep(.5); front(outside); check(wait('outside', 3), 'another window is in front')
    if helper: subprocess.run(helper, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    check(not wait(APP, 4), 'it stays there')
    subprocess.run(['wine', EXE, 'quit']); time.sleep(1)
print(fails, 'failures'); sys.exit(bool(fails))
