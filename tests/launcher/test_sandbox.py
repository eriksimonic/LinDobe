"""The Flatpak's one sandbox per prefix: which commands need it, and when its broker leaves."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time
import unittest


ROOT = Path(__file__).resolve().parents[2]
LAUNCHER = ROOT / 'bin' / 'lindobe'


class Sandbox(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.env = dict(os.environ, LINDOBE_SRC=str(ROOT), WINEPREFIX=self.tmp.name, HOME=self.tmp.name,
                        LINDOBE_HOME=self.tmp.name, ADOBE_APP_CATALOG=str(ROOT / 'config' / 'apps.txt'))

    def bash(self, script, *args, **kwargs):
        script = 'cmd=; source "$LINDOBE_SRC/bin/sandbox-host.sh"; ' + script
        return subprocess.run(['bash', '-c', script, 'test', *args], env=self.env, capture_output=True, text=True, **kwargs)

    def test_commands(self):
        """Every app and every command that runs Wine needs the sandbox, the others and typing errors don't."""
        apps = [line.split('|')[0] for line in (ROOT / 'config' / 'apps.txt').read_text().splitlines() if line.strip()]
        self.assertIn('photoshop', apps)
        yes = apps + ['run', 'pipe', 'winecfg', 'regedit', 'drives', 'theme', 'files', 'plugin', 'off']
        no = ['', '-h', '--help', 'help', 'version', '--version', '-V', 'setup', 'launchers', 'report', 'update', 'mcp',
              'shell', 'fix-signin', 'photoshp', 'photo.hop', 'Adobe Photoshop 2027']
        for name in yes + no:
            with self.subTest(name):
                self.assertEqual(self.bash('aw_needs_host "$1"', name).returncode == 0, name in yes)
        # a command added to the launcher has to be put on one of the two lists
        cases = LAUNCHER.read_text().split('\ncase "$cmd" in\n', 1)[1].split('\nesac\n', 1)[0]
        for names in re.findall(r'^  ([a-z][a-z|-]*)\)', cases, re.M):
            for name in names.split('|'):
                self.assertIn(name, yes + no)

    def broker(self, owner, seconds):
        """Starts the broker with short rounds; the seconds it ran, or None when it was still there at the end."""
        start = time.monotonic()
        try:
            r = self.bash('mkfifo "$1/requests"; aw_broker_wait=0.2; aw_broker "$1" "$2"', self.tmp.name, str(owner), timeout=seconds)
        except subprocess.TimeoutExpired:
            return None
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertFalse(os.path.exists(self.tmp.name + '/requests'))
        return time.monotonic() - start

    def test_broker_leaves_with_its_command(self):
        ended = subprocess.Popen(['true'])
        ended.wait()
        self.assertIsNotNone(self.broker(ended.pid, 3))

    def test_broker_waits_for_its_command(self):
        """Between the start of a command and its first Wine program there is no server yet: the broker has to stay."""
        self.assertIsNone(self.broker(os.getpid(), 2))

    def test_version_and_help(self):
        version = (ROOT / 'VERSION').read_text().strip()
        for name in ('version', '--version', '-V'):
            r = subprocess.run([LAUNCHER, name], env=self.env, capture_output=True, text=True)
            self.assertEqual((r.returncode, r.stdout), (0, f'LinDobe {version}\n'))
        for name in ('help', '--help', '-h'):
            r = subprocess.run([LAUNCHER, name], env=self.env, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0)
            for word in ('lindobe setup', 'lindobe mcp', 'lindobe pipe', 'lindobe version', 'Apps: photoshop'):
                self.assertIn(word, r.stdout)
            self.assertNotIn('source ', r.stdout)
        r = subprocess.run([LAUNCHER, 'photoshp'], env=self.env, capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        self.assertIn('unknown command: photoshp', r.stderr)


if __name__ == '__main__':
    unittest.main()
