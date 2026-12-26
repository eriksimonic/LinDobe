"""Light or dark colours that follow the desktop (bin/theme.sh), under set -euo pipefail as in setup-prefix.sh."""
import os, pathlib, subprocess, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class Theme(unittest.TestCase):
    def run_theme(self, portal, calls='aw_follow_theme', mode='auto', applied=None, server='none', tool='gdbus',
                  key=True, fails=''):
        """portal: what the desktop's portal answers, key: the prefix has colours of its own, fails: the reg command that
        fails -> (exit code, colour files imported, applied colours)"""
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); prefix = t / 'prefix'; prefix.mkdir(); (prefix / 'user.reg').touch()
            if mode: (prefix / '.lindobe-theme').write_text(mode + '\n')
            if applied:
                (prefix / '.lindobe-theme-applied').write_text(applied + '\n')
                (prefix / '.lindobe-theme-before.reg').write_text('before')
            script = ('set -euo pipefail; LINDOBE_SRC=$1; source "$1/bin/theme.sh"\n'
                      'aw_server_state() { echo "$SERVER"; }\n'
                      'wine() { case "$*" in\n'
                      '"reg $FAILS "*) return 1 ;;\n'
                      '"reg query HKCU"*Colors) [ -n "$KEY" ] ;;\n'
                      r'"reg export HKCU"*Colors\ \\\\\?\\unix/*\ /y) echo saved > "${4#*unix}"; echo save >> "$LOG" ;;' '\n'
                      r'"reg import \\\\"?"\\unix/"*) f=${3#*unix}; grep -qs "^\[-" "$f" && f=remove; echo "$f" >> "$LOG" ;;' '\n'
                      '"reg delete "*ModernLook*) echo classic >> "$LOG" ;;\n'
                      '*) echo "unexpected: $*" >> "$LOG" ;; esac; }\n'
                      'command() { [ "$2" = "$TOOL" ]; }\n'
                      'timeout() { [ -n "$PORTAL" ] && echo "$PORTAL"; }\n' + calls)
            r = subprocess.run(['bash', '-c', script, 'x', str(ROOT)], capture_output=True, text=True, env=dict(
                os.environ, WINEPREFIX=str(prefix), LOG=str(t / 'log'), PORTAL=portal, SERVER=server, TOOL=tool,
                KEY='x' if key else '', FAILS=fails or 'none'))
            log = (t / 'log').read_text().split() if (t / 'log').exists() else []
            f = prefix / '.lindobe-theme-applied'
            if not fails: self.assertEqual(f.exists(), (prefix / '.lindobe-theme-before.reg').exists())
            for name in log:
                if name.endswith('-colors.reg'): self.assertTrue(os.path.exists(name), name)
            return r.returncode, [os.path.basename(n) for n in log], f.read_text().strip() if f.exists() else None

    def test_follows_the_desktop(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)'), (0, ['save', 'dark-colors.reg'], 'dark'))
        self.assertEqual(self.run_theme('(<<uint32 2>>,)'), (0, ['save', 'light-colors.reg'], 'light'))
        self.assertEqual(self.run_theme('(<<uint32 0>>,)'), (0, ['save', 'light-colors.reg'], 'light'))

    def test_dbus_send(self):
        self.assertEqual(self.run_theme('   variant       variant          uint32 1', tool='dbus-send'),
                         (0, ['save', 'dark-colors.reg'], 'dark'))

    def test_no_answer(self):
        """a new installation is light then, and the colours stay as they are later"""
        self.assertEqual(self.run_theme(''), (0, ['save', 'light-colors.reg'], 'light'))
        self.assertEqual(self.run_theme('', tool='none'), (0, ['save', 'light-colors.reg'], 'light'))
        self.assertEqual(self.run_theme('', applied='dark'), (0, [], 'dark'))

    def test_existing_installation_keeps_its_look(self):
        """no .lindobe-theme: made before 0.8.9"""
        for calls in ('aw_follow_theme', 'aw_follow_theme setup', 'aw_theme'):
            self.assertEqual(self.run_theme('(<<uint32 1>>,)', mode=None, calls=calls), (0, [], None))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', mode=None, calls='aw_theme auto'),
                         (0, ['save', 'dark-colors.reg'], 'dark'))

    def test_classic_goes_back(self):
        back = ['classic', '.lindobe-theme-before.reg']
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', calls='aw_theme classic', applied='dark'), (0, back, None))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', calls='aw_theme classic\naw_follow_theme'), (0, [], None))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', calls='aw_theme classic', applied='dark', server='here'),
                         (0, [], 'dark'))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', mode='classic', applied='dark'), (0, back, None))

    def test_without_colours_of_its_own(self):
        """nothing to save, and going back removes ours"""
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', key=False), (0, ['dark-colors.reg'], 'dark'))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', key=False, calls='aw_follow_theme\naw_theme classic'),
                         (0, ['dark-colors.reg', 'classic', 'remove'], None))

    def test_a_failure_is_not_taken_for_done(self):
        """regedit reported success even when it had found no file (#219)"""
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', fails='import'), (0, ['save'], None))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', fails='export'), (0, [], None))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', calls='aw_theme classic', applied='dark', fails='import'),
                         (0, ['classic'], 'dark'))

    def test_new_installation_is_marked(self):
        """setup-prefix.sh marks only a prefix that it makes, before the first boot"""
        line = [l for l in (ROOT / 'scripts/setup-prefix.sh').read_text().splitlines() if l.startswith('[ -f "$WINEPREFIX/system.reg" ]')]
        self.assertEqual(len(line), 1)
        for existing in (False, True):
            with tempfile.TemporaryDirectory() as t:
                prefix = pathlib.Path(t) / 'prefix'
                if existing: prefix.mkdir(); (prefix / 'system.reg').touch()
                subprocess.run(['bash', '-ec', 'wineboot() { [ -f "$WINEPREFIX/.lindobe-theme" ]; }\n' + line[0]],
                               env=dict(os.environ, WINEPREFIX=str(prefix)), check=True)
                self.assertEqual((prefix / '.lindobe-theme').exists(), not existing)

    def test_only_when_it_changes(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', calls='aw_follow_theme\naw_follow_theme'),
                         (0, ['save', 'dark-colors.reg'], 'dark'))
        self.assertEqual(self.run_theme('(<<uint32 2>>,)', applied='dark'), (0, ['light-colors.reg'], 'light'))

    def test_not_while_programs_run(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', server='here'), (0, [], None))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', server='here', calls='aw_follow_theme setup'),
                         (0, ['save', 'dark-colors.reg'], 'dark'))

    def test_modes(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', mode='light'), (0, ['save', 'light-colors.reg'], 'light'))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', mode='keep'), (0, [], None))
        self.assertEqual(self.run_theme('(<<uint32 2>>,)', calls='aw_theme dark'), (0, ['save', 'dark-colors.reg'], 'dark'))
        self.assertEqual(self.run_theme('', calls='aw_theme pink')[0], 2)


if __name__ == '__main__':
    unittest.main()
