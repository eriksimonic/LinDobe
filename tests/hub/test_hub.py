"""The LinDobe window (hub/): each page opens, with the pup in the right mood, on a made-up home and a stand-in for
bin/lindobe, so nothing is downloaded or started. Needs GTK 4, libadwaita and a display:
  xvfb-run -a python3 -B -m unittest discover -s tests/hub -v"""
import importlib.machinery, importlib.util, os, pathlib, shutil, sys, tempfile, time, unittest, unittest.mock

ROOT = pathlib.Path(__file__).resolve().parents[2]
os.environ.update(GSK_RENDERER='cairo', GDK_DEBUG='no-portals', GTK_A11Y='none')
STAND_IN = '''#!/bin/bash
case "$1 $2" in
  'update --check') echo '{"newer": false}' ;;
  'update --yes') echo 'progress 50'; echo 'No connection'; exit 1 ;;
  'setup '*) echo 'Registering fonts'; exit "$(cat "$LINDOBE_HOME/setup-result")" ;;
esac
'''


class Hub(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.TemporaryDirectory(); t = pathlib.Path(cls.dir.name); cls.home = t / 'data'
        cls.prefix = cls.home / 'prefix'; (t / 'bin').mkdir(); cls.home.mkdir()
        for name in ('hub', 'config'): shutil.copytree(ROOT / name, t / name)
        for name in ('VERSION', 'bin/env.sh'): shutil.copy(ROOT / name, t / name)
        (t / 'bin/lindobe').write_text(STAND_IN); (t / 'bin/lindobe').chmod(0o755)
        os.environ.update(LINDOBE_HOME=str(cls.home), WINEPREFIX=str(cls.prefix))
        sys.path.insert(0, str(t / 'hub'))
        loader = importlib.machinery.SourceFileLoader('hub', str(t / 'hub/lindobe-hub'))
        cls.hub = importlib.util.module_from_spec(importlib.util.spec_from_loader('hub', loader)); loader.exec_module(cls.hub)
        import pup; cls.pup = pup
        cls.hub.gpus = lambda: [('A graphics card', 'AMD')]; cls.hub.NEED_GB = 0
        cls.app = cls.hub.Adw.Application(application_id=None); cls.app.register(None)

    @classmethod
    def tearDownClass(cls): cls.dir.cleanup()

    def setUp(self):
        shutil.rmtree(self.prefix, ignore_errors=True)
        for f in ('setup-version', 'setup-result'): (self.home / f).unlink(missing_ok=True)

    def installed(self, *files):
        for f in ('system.reg', *files):
            f = self.prefix / f; f.parent.mkdir(parents=True, exist_ok=True); f.touch()
        (self.home / 'setup-version').write_text(self.hub.VERSION + '\n')

    def open(self):
        w = self.hub.Hub(self.app); w.auto = False; w.present(); self.addCleanup(w.destroy); return w

    def until(self, w, page, mood):
        """lets the window work until it shows this page with the pup in this mood"""
        end = time.monotonic() + 10; loop = self.hub.GLib.MainContext.default()
        while (now := (w.stack.get_visible_child_name(), w.pup.mood)) != (page, mood) or not w.pup.get_mapped():
            self.assertLess(time.monotonic(), end, f'shows {now}, not {(page, mood)}')
            while loop.pending(): loop.iteration(False)
            time.sleep(0.01)

    def test_pictures(self):
        for mood, steps in self.pup.MOODS.items():
            for picture, ms in steps:
                self.assertEqual({len(picture), *map(len, picture)}, {self.pup.SIZE}, mood)
                self.assertLessEqual(set(''.join(picture)), {'.', *self.pup.COLOURS}, mood); self.assertGreaterEqual(ms, 90)

    def test_first_start(self):
        (self.home / 'setup-result').write_text('0'); w = self.open(); self.until(w, 'check', 'idle')
        w.prepare(); self.assertEqual(w.pup.mood, 'work')
        (self.prefix).mkdir(); (self.prefix / 'system.reg').touch(); self.until(w, 'cc', 'box')

    def test_setup_fails(self):
        (self.home / 'setup-result').write_text('1'); w = self.open(); w.prepare(); self.until(w, 'prepare', 'worried')

    def test_apps(self):
        cc, ps = ('drive_c/Program Files/Adobe/' + p for p in ('Adobe Creative Cloud/ACC/Creative Cloud.exe',
                                                               'Adobe Photoshop 2027/Photoshop.exe'))
        self.installed(cc); w = self.open(); self.until(w, 'apps', 'idle')
        self.assertIs(w.words.get_next_sibling(), w.pup)                         # no balloon without apps
        self.assertLessEqual(max(w.pup.measure(o, -1).natural for o in self.hub.Gtk.Orientation), 64)
        self.installed(cc, ps); w = self.open(); self.until(w, 'apps', 'brush')
        balloon = w.words.get_next_sibling(); balloon.over.emit('enter', 1.0, 1.0); self.assertEqual(w.pup.mood, 'treat')
        balloon.over.emit('leave'); self.assertEqual(w.pup.mood, 'brush'); opened = []
        w.treat = lambda: opened.append(1); w.apps_page(); w.words.get_next_sibling().emit('clicked'); self.assertEqual(opened, [1])
        w.launch('photoshop'); self.assertEqual(w.pup.mood, 'happy'); self.until(w, 'apps', 'brush')
        w.signin_page(); self.until(w, 'signin', 'key')
        w.update_info = dict(latest='9', current='8'); w.update(); self.until(w, 'update', 'worried')

    def test_report(self):
        """a problem report: shown whole, copied for a comment, and sent with an address that GitHub takes"""
        text = ('| App / command | photoshop |\n| Distribution | Example 1 |\n\n**Memory**\n<details><summary>Log</summary>\n\n```\n'
                + ''.join(f'line {i} of the log\n' for i in range(900)) + '```\n')
        (self.home / 'report-1.md').write_text(text); scripts = pathlib.Path(self.hub.SRC) / 'scripts'; scripts.mkdir()
        (scripts / 'report.sh').write_text('#!/bin/bash\nprintf "%s|" "$@" > "$LINDOBE_HOME/asked"\necho "report saved: $LINDOBE_HOME/report-1.md"\n')
        (scripts / 'report.sh').chmod(0o755); shutil.copy(ROOT / 'scripts/report-page.py', scripts)
        w = self.open(); w.report_preview('', 'it froze, twice'); d = w.get_visible_dialog()
        self.assertEqual((self.home / 'asked').read_text(), '--save-only|--note|it froze, twice|')
        self.assertEqual(d.get_heading(), 'This is the whole report'); copied = []
        with unittest.mock.patch.object(self.hub.Gtk, 'UriLauncher') as page:
            for answer, pages in ('close', 0), ('cancel', 0), ('copy', 0), ('send', 1):
                w.get_clipboard().set('something else'); d.emit('response', answer); self.assertEqual(page.call_count, pages, answer)
                w.get_clipboard().read_text_async(None, lambda c, r: copied.append(c.read_text_finish(r)))
                while not copied: self.hub.GLib.MainContext.default().iteration(True)
                got = copied.pop()
                if answer == 'copy':
                    self.assertLess(len(got), 10000); self.assertTrue(got.startswith(text[:60]) and got.endswith(text[-5000:]))
                else: self.assertEqual(got, text if answer == 'send' else 'something else', answer)
        self.assertRegex(page.call_args.kwargs['uri'], r'^https://github\.com/.+/issues/new\?.*photoshop.*clipboard')
        self.assertLess(len(page.call_args.kwargs['uri']), 3500)

    def test_still_without_animations(self):
        w = self.open(); s = w.get_settings(); s.set_property('gtk-enable-animations', False)
        self.addCleanup(s.set_property, 'gtk-enable-animations', True)
        w.pup.feel('happy', 3); w.pup.play(); self.assertEqual((w.pup.mood, w.pup.timer), ('idle', 0))


if __name__ == '__main__': unittest.main()
