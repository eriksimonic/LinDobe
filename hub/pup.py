"""LinDobe's mascot: a small pixel dog that sits beside the installer and the menus.

A picture is rows of letters, one letter per pixel; "." is see-through and the other letters are colours (COLOURS). Parts
are put on a 32 x 32 grid by pose(), and a mood is a list of (picture, milliseconds) that repeats."""
import math, time
import gi
gi.require_version('Gtk', '4.0')
from gi.repository import Gtk, Gdk, GLib, Graphene

COLOURS = dict(
    W='#a67f50', m='#80603f', d='#57402f', L='#cfac78', T='#d3c4b6', t='#a99a8e', E='#f3ece1',    # coat, muzzle, white chest
    K='#1e1917', N='#4d413d', A='#d8a63f', H='#ffffff', Q='#e58c95',                              # eyes, nose, tongue
    C='#3c3c44', c='#9a9ca6', V='#8a55b5', v='#6a3f8f',                                           # collar and its heart tag
    G='#ffc83d', g='#d99a1c', P='#ff6f9f', B='#a02c63', S='#c9d2dc', b='#dcb685', f='#a87c49', w='#7cc4ff', z='#8f9baa')
SIZE, TIMES = 32, 2           # a picture's pixels, and how large each is on screen: 64 x 64 at most, small and quiet


def _mirror(text):
    return [r + r[::-1] for r in text.split()]


HEAD = _mirror('''
..........WWWWWW
........WWWWWWWW
.......WWWWWWWWW
......WWWWWWWWWW
......WWWWWWWWWW
......WWWWWWWWWW
......WWWWWWWWWW
......WWWWWWWWWT
......WWWWWWWWTT
......WWWWWWWTTT
......WWWWWTTTTT
.......WWTTTTTNN
........TTTTTTNN
.........TTTTTTN
.........TTTTTTT
..........tttttt''')
EAR = '..dd. .dddd ddddd ddddd ddddd ddddd ddddd ddddd .dddd .ddd. ..d..'.split()
BODY = _mirror('''
.........CCCCCCC
.........WWccccc
........WWWWEEEE
........WWWWEEEE
.......WWWWWEEEE
.......WWWWWWEEE
.......WWmWWWWEE
......WWWmWWWWWW
......WWWmWWWWWW
......WWWmWWWWmm
......WTTmTTTTmm
......TTTTTTTTT.''')
TAG = 'VV..VV VVVVVV .VVVV. ..vv..'.split()
TAILS = ['...mm ..mmm ..mm. .mmm. mmm.. mm...'.split(), '..... ..... ..mmm .mmmm mmm.. mm...'.split(),
         '.mm.. .mm.. .mm.. .mm.. mmm.. mm...'.split()]
EYES = dict(open=(['HK', 'KK', 'KK', 'AA'], 10, 20), shut=(['...', 'KKK', '...'], 9, 20), glad=(['.K.', 'K.K', '...'], 9, 20),
            left=(['KK', 'HK', 'KK', 'AA'], 9, 19), right=(['KK', 'KH', 'KK', 'AA'], 11, 21))
HELMET = ('......GGGGGGGG...... ....GGGGGggGGGGG.... ...GGGGGGggGGGGGG... ..GGGGGGGggGGGGGGG.. ..GGGGGGGggGGGGGGG.. '
          'gggggggggggggggggggg').split()
HAMMER_UP = 'SSSSS SSSSS ..B.. ..B.. ..B.. ..B.. .TTT. .TTT.'.split()
HAMMER_DOWN = '....SS TBBBSS TBBBSS ....SS'.split()
SPARK = 'G.G ... G.G'.split()
BOX = ['f' * 28] + ['f' + 'b' * 26 + 'f'] * 3 + ['f' + 'b' * 11 + 'EEEE' + 'b' * 11 + 'f'] * 2 + ['f' + 'b' * 26 + 'f'] * 5 + ['f' * 28]
FLAP = 'ff.... bbff.. .bbbff ...bbb'.split()
PAWS = 'TTTT TTTT tTtT'.split()
KEY = '.KKKK.......... KGGGGKKKKKKKKKK KGKKGGGGGGGGGGK KggggKKKKgKgKK. .KKKK...KKKKK..'.split()
BRUSH = '.PP................... PPPSSBBBBBBBBBBBBBBBBB .PPSSBBBBBBBBBBBBBBBB.'.split()
BONE = '.dd..........dd. dEEddddddddddEEd dEEEEEEEEEEEEEEd .dEEEEEEEEEEEEd. dEEEEEEEEEEEEEEd dEEddddddddddEEd .dd..........dd.'.split()
HEART = '.P.P. PPPPP .PPP. ..P..'.split()
DROP = '.w ww ww'.split()
ZED = 'zzzz ..z. .z.. zzzz'.split()


def _put(g, part, x, y):
    for j, row in enumerate(part):
        for i, c in enumerate(row):
            if c != '.' and 0 <= y + j < SIZE and 0 <= x + i < SIZE: g[y + j][x + i] = c


def pose(eyes='open', tail=0, head=0, up=0, ears=0, tongue=False, worry=False, body=True, front=(), back=()):
    """one picture; head, up and ears move by so many pixels, front and back are (part, x, y) before and behind the pup"""
    g = [['.'] * SIZE for _ in range(SIZE)]; y = 4 - up; h = y + head
    for p in back: _put(g, *p)
    if body:
        _put(g, TAILS[tail], 25, y + 17); _put(g, BODY, 0, y + 16); _put(g, TAG, 13, y + 18)
    _put(g, HEAD, 0, h)
    for x, ear in ((3, EAR), (24, [r[::-1] for r in EAR])): _put(g, ear, x, h + 2 + ears)
    part, left, right = EYES[eyes]
    _put(g, part, left, h + 6); _put(g, part, right, h + 6)
    for x, d in ((11, 1), (19, -1)):                              # the two light spots over the eyes
        _put(g, ['L'], x, h + 4 - (worry and d < 0)); _put(g, ['L'], x + 1, h + 4 - (worry and d > 0))
    if tongue: _put(g, ['QQ', 'QQ'], 15, h + 14)
    for p in front: _put(g, *p)
    return tuple(''.join(r) for r in g)


def _box(head, eyes='open', tail=0):
    return pose(eyes=eyes, head=head, body=False, back=((FLAP, 0, 17), ([r[::-1] for r in FLAP], 26, 17)),
                front=((BOX, 2, 20), (PAWS, 8, 19), (PAWS, 20, 19)))


def _work(hammer, eyes='open', head=0, tail=0):
    hit = ((HAMMER_DOWN, 25, 26), (SPARK, 28, 21)) if hammer else ((HAMMER_UP, 26, 14),)
    return pose(eyes=eyes, head=head + 1, tail=2, front=((HELMET, 6, 1 + head),) + hit)


_brush, _key, _bone = ((BRUSH, 4, 18),), ((KEY, 12, 18),), ((BONE, 8, 25),)
MOODS = {
    'idle': [(pose(), 1400), (pose(tail=1), 170), (pose(), 170), (pose(tail=1), 170), (pose(), 900), (pose('shut'), 130),
             (pose(), 1700), (pose('left'), 700), (pose(), 600), (pose('shut'), 130)],
    'brush': [(pose(front=_brush), 1500), (pose(tail=1, front=_brush), 170), (pose(front=_brush), 170),
              (pose(tail=1, front=_brush), 170), (pose(front=_brush), 1000), (pose('shut', front=_brush), 130),
              (pose(front=_brush), 1300), (pose('right', front=_brush), 800)],
    'work': [(_work(0), 260), (_work(1, 'shut', 1), 200), (_work(0), 260), (_work(1, 'shut', 1), 200), (_work(0), 520)],
    'box': [(_box(4), 700), (_box(3), 90), (_box(2, 'left'), 800), (_box(2, 'right'), 700), (_box(2, 'shut'), 130),
            (_box(2), 500), (_box(3), 90), (_box(5, 'shut'), 400)],
    'key': [(pose(front=_key), 1200), (pose('left', front=_key), 600), (pose('shut', front=_key), 130), (pose(front=_key, tail=1), 170),
            (pose(front=_key), 170), (pose(front=_key, tail=1), 170)],
    'treat': [(pose('glad', 0, 1, tongue=True, front=_bone), 150), (pose('glad', 1, tongue=True, front=_bone), 150)],
    'happy': [(pose('glad', 1, tongue=True, front=((HEART, 26, 6),)), 170),
              (pose('glad', up=2, ears=-1, tongue=True, front=((HEART, 26, 3),)), 150),
              (pose('glad', 1, up=3, ears=-1, tongue=True, front=((HEART, 27, 1),)), 170),
              (pose('glad', up=2, ears=-1, tongue=True, front=((HEART, 27, 0),)), 150)],
    'worried': [(pose(tail=1, ears=2, worry=True, front=((DROP, 28, 3),)), 900),
                (pose(tail=1, ears=2, worry=True, front=((DROP, 28, 5),)), 500),
                (pose('shut', 1, ears=2, worry=True, front=((DROP, 28, 7),)), 150),
                (pose('left', 1, ears=2, worry=True), 800)],
    'sleep': [(pose('shut', 1, head=2, ears=1, front=((ZED, 26, 4),)), 1100),
              (pose('shut', 1, head=3, ears=1, front=((ZED, 25, 6), (ZED, 28, 0))), 1300)],
}


def style(display):
    css = Gtk.CssProvider(); css.load_from_string('button.balloon { background: none; box-shadow: none; padding: 0; '
                                                  'min-height: 0; color: #1e1917; font-size: 75%; margin-right: -16px; }')
    Gtk.StyleContext.add_provider_for_display(display, css, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)


def _cell(widget):
    """-> screen pixels for one drawn pixel, a whole number, and the screen's scale"""
    native = widget.get_native(); surface = native and native.get_surface(); scale = surface.get_scale() if surface else 1
    return max(1, int(TIMES * scale)), scale


def _grid(widget, x, y):
    """-> the same, and how far the point x, y in the widget is off the screen's pixels"""
    native = widget.get_native(); left, top = native.get_surface_transform(); k, scale = _cell(widget)
    at = widget.compute_point(native, Graphene.Point().init(x, y))[1]
    return k, scale, *((round(v * scale) - v * scale) / scale for v in (at.x + left, at.y + top))


class Pup(Gtk.Widget):
    """The pup on screen, small and in the corner. It only moves while it can be seen and while animations are on in the
    desktop's settings, sleeps when nothing happened for three minutes, and is happy about a click."""
    NAP = 180

    def __init__(self, mood='idle', **kw):
        super().__init__(accessible_role=Gtk.AccessibleRole.PRESENTATION, valign=Gtk.Align.END, **kw)
        self.usual = self.mood = mood; self.step = self.timer = self.rounds = 0; self.seen = time.monotonic()
        click = Gtk.GestureClick(); click.connect('pressed', lambda *_: self.feel('happy', 3)); self.add_controller(click)
        self.connect('map', self.shown); self.connect('unmap', self.hidden)

    def shown(self, _):
        self.surface = self.get_native().get_surface(); self.play()
        self.scaled = self.surface.connect('notify::scale', lambda *_: self.queue_resize())

    def hidden(self, _):
        self.surface.disconnect(self.scaled); self.stop()

    def moves(self):
        return self.get_settings().get_property('gtk-enable-animations')

    def feel(self, mood, rounds=0):
        """from now on this mood; with rounds, only that many times and then the usual one again"""
        if rounds and not self.moves(): return
        self.mood, self.step, self.rounds, self.seen = mood, 0, rounds, time.monotonic()
        if not rounds: self.usual = mood
        if self.get_mapped(): self.play()

    def wake(self):
        self.seen = time.monotonic()
        if self.mood == 'sleep': self.feel(self.usual)

    def play(self):
        self.stop(); self.queue_draw()
        if self.moves():
            self.timer = GLib.timeout_add(MOODS[self.mood][self.step][1], self.next)

    def stop(self):
        if self.timer: GLib.source_remove(self.timer); self.timer = 0

    def next(self):
        self.timer = 0; self.step += 1
        if self.step == len(MOODS[self.mood]):
            self.step = 0
            if self.rounds:
                self.rounds -= 1
                if not self.rounds: self.mood = self.usual
            elif self.mood in ('idle', 'brush') and time.monotonic() - self.seen > self.NAP: self.mood = 'sleep'
        self.play(); return False

    def do_measure(self, *_):
        k, scale = _cell(self); n = math.ceil(SIZE * k / scale); return n, n, -1, -1

    def do_snapshot(self, snapshot):
        # Drawn in the screen's own pixels and on their grid, so it is sharp at 125% and 150% too: GTK draws a scaled
        # texture at 100% first and then stretches that.
        w, h = self.get_width(), self.get_height(); k, scale, x, y = _grid(self, w, h); size = SIZE * k / scale
        rows = (b''.join((bytes.fromhex(COLOURS[c][1:]) + b'\xff' if c != '.' else bytes(4)) * k for c in row) * k
                for row in MOODS[self.mood][self.step][0])
        picture = Gdk.MemoryTexture.new(SIZE * k, SIZE * k, Gdk.MemoryFormat.R8G8B8A8, GLib.Bytes.new(b''.join(rows)), SIZE * k * 4)
        snapshot.append_texture(picture, Graphene.Rect().init(x + w - size, y + h - size, size, size))


class Balloon(Gtk.Button):
    """What the pup says: a button in the shape of a speech balloon that points at the pup on its right, which gets a treat
    while the pointer is on it."""

    def __init__(self, text, pup, action):
        super().__init__(label=text, valign=Gtk.Align.CENTER, margin_bottom=12); self.set_css_classes(['balloon', 'caption-heading'])
        for side, n in (('top', 6), ('bottom', 6), ('start', 9), ('end', 13)): self.get_child().set_property(f'margin-{side}', n)
        self.get_child().set_justify(Gtk.Justification.CENTER)
        self.set_cursor_from_name('pointer'); self.connect('clicked', lambda *_: action())
        self.over = Gtk.EventControllerMotion(); self.over.connect('enter', lambda *_: (pup.feel('treat', 99), self.queue_draw()))
        self.over.connect('leave', lambda *_: (pup.feel(pup.usual), self.queue_draw())); self.add_controller(self.over)

    def do_snapshot(self, snapshot):
        end = self.get_width(); k, scale, x, y = _grid(self, end, 0); u = k / scale
        w, h = round(end / u) - 2, round(self.get_height() / u); x += end - (w + 2) * u      # the tip stays where it is
        edge, fill = '#57402f', '#ffe9b8' if self.over.contains_pointer() else '#ffffff'; m = h // 2
        for colour, a, b, c, d in ((edge, 1, 0, w - 2, h), (edge, 0, 1, w, h - 2), (edge, w, m - 1, 1, 3), (edge, w + 1, m, 1, 1),
                                   (fill, 1, 1, w - 2, h - 2), (fill, w - 1, m - 1, 1, 3), (fill, w, m, 1, 1)):
            rgba = Gdk.RGBA(); rgba.parse(colour)
            snapshot.append_color(rgba, Graphene.Rect().init(x + a * u, y + b * u, c * u, d * u))
        Gtk.Button.do_snapshot(self, snapshot)
