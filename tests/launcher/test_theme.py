"""Light or dark colours that follow the desktop (bin/theme.sh), under set -euo pipefail as in setup-prefix.sh."""
import os, pathlib, subprocess, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class Theme(unittest.TestCase):
    def run_theme(self, portal, calls='aw_follow_theme', mode=None, applied=None, server='none', tool='gdbus'):
        """portal: what the desktop's portal answers -> (exit code, colour files imported, applied colours)"""
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); prefix = t / 'prefix'; prefix.mkdir(); (prefix / 'user.reg').touch()
            if mode: (prefix / '.lindobe-theme').write_text(mode + '\n')
            if applied: (prefix / '.lindobe-theme-applied').write_text(applied + '\n')
            script = ('set -euo pipefail; LINDOBE_SRC=$1; source "$1/bin/theme.sh"\n'
                      'aw_server_state() { echo "$SERVER"; }\n'
                      'wine() { echo "${@: -1}" >> "$LOG"; }\n'
                      'command() { [ "$2" = "$TOOL" ]; }\n'
                      'timeout() { [ -n "$PORTAL" ] && echo "$PORTAL"; }\n' + calls)
            r = subprocess.run(['bash', '-c', script, 'x', str(ROOT)], capture_output=True, text=True, env=dict(
                os.environ, WINEPREFIX=str(prefix), LOG=str(t / 'log'), PORTAL=portal, SERVER=server, TOOL=tool))
            log = (t / 'log').read_text().split() if (t / 'log').exists() else []
            for name in log: self.assertTrue(os.path.exists(name), name)
            f = prefix / '.lindobe-theme-applied'
            return r.returncode, [os.path.basename(n) for n in log], f.read_text().strip() if f.exists() else None

    def test_follows_the_desktop(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)'), (0, ['dark-colors.reg'], 'dark'))
        self.assertEqual(self.run_theme('(<<uint32 2>>,)'), (0, ['light-colors.reg'], 'light'))
        self.assertEqual(self.run_theme('(<<uint32 0>>,)'), (0, ['light-colors.reg'], 'light'))

    def test_dbus_send(self):
        self.assertEqual(self.run_theme('   variant       variant          uint32 1', tool='dbus-send'),
                         (0, ['dark-colors.reg'], 'dark'))

    def test_no_answer_changes_nothing(self):
        self.assertEqual(self.run_theme(''), (0, [], None))
        self.assertEqual(self.run_theme('', tool='none'), (0, [], None))

    def test_only_when_it_changes(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', calls='aw_follow_theme\naw_follow_theme'),
                         (0, ['dark-colors.reg'], 'dark'))
        self.assertEqual(self.run_theme('(<<uint32 2>>,)', applied='dark'), (0, ['light-colors.reg'], 'light'))

    def test_not_while_programs_run(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', server='here'), (0, [], None))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', server='here', calls='aw_follow_theme setup'),
                         (0, ['dark-colors.reg'], 'dark'))

    def test_modes(self):
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', mode='light'), (0, ['light-colors.reg'], 'light'))
        self.assertEqual(self.run_theme('(<<uint32 1>>,)', mode='keep'), (0, [], None))
        self.assertEqual(self.run_theme('(<<uint32 2>>,)', calls='aw_theme dark'), (0, ['dark-colors.reg'], 'dark'))
        self.assertEqual(self.run_theme('', calls='aw_theme pink')[0], 2)


if __name__ == '__main__':
    unittest.main()
