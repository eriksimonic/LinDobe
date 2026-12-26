"""What DxO PureRAW 6 needs reaches only PureRAW (bin/pureraw.sh), under set -euo pipefail as in setup-prefix.sh."""
import os, pathlib, subprocess, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class PureRAW(unittest.TestCase):
    def run_sh(self, calls, prefix, wine='echo "$*" >> "$LOG"'):
        script = ('set -euo pipefail; LINDOBE_SRC=$1; source "$1/bin/pureraw.sh"\n'
                  'wine() { ' + wine + '; }\n' + calls)
        r = subprocess.run(['bash', '-c', script, 'x', str(ROOT)], capture_output=True, text=True,
                           env=dict(os.environ, WINEPREFIX=str(prefix), LOG=str(prefix / 'log')))
        self.assertEqual((r.returncode, r.stderr), (0, ''))
        log = prefix / 'log'
        return r.stdout, log.read_text().splitlines() if log.exists() else []

    def test_settings_once(self):
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t)
            self.assertEqual(self.run_sh('aw_pureraw_settings', t)[1], [])  # no prefix yet
            (t / 'user.reg').touch()
            log = self.run_sh('aw_pureraw_settings; aw_pureraw_settings', t)[1]
            self.assertEqual(log, [rf'reg import \\?\unix{ROOT}/config/pureraw.reg'])

    def test_settings_again_when_they_change(self):
        """also after the first version of this, which left an empty file"""
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); (t / 'user.reg').touch(); (t / '.lindobe-pureraw').touch()
            self.assertEqual(len(self.run_sh('aw_pureraw_settings; aw_pureraw_settings', t)[1]), 1)

    def test_settings_again_after_a_failure(self):
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); (t / 'user.reg').touch()
            self.run_sh('aw_pureraw_settings', t, wine='return 1')
            self.assertEqual(len(self.run_sh('aw_pureraw_settings', t)[1]), 1)

    def test_only_pureraw(self):
        """and both of its programs get the same C++ runtime"""
        keys = {}
        for line in (ROOT / 'config/pureraw.reg').read_text().splitlines():
            if line.startswith('['): values = keys[line.strip('[]').split('AppDefaults\\')[1]] = []
            elif line.startswith('"'): values.append(line)
        self.assertEqual(sorted(keys), [r'PureRAWv6.exe\DllOverrides', r'PureRAWv6.exe\Environment',
                                        r'PureRAWv6_saver.exe\DllOverrides'])
        saver = keys[r'PureRAWv6_saver.exe\DllOverrides']
        self.assertEqual(len(saver), 8)
        for value in saver: self.assertTrue(value.endswith('"="native,builtin"'), value)
        self.assertEqual(keys[r'PureRAWv6.exe\DllOverrides'], ['"microsoft.windowsappruntime.bootstrap"="builtin"'] + saver)

    def test_folder(self):
        """found without starting Wine, whose services would keep $(...) open"""
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); own = t / 'drive_c/DxO/DxO PureRAW 6'; own.mkdir(parents=True)
            (t / 'dosdevices').mkdir(); (t / 'dosdevices/c:').symlink_to('../drive_c')
            win = f'{t}/dosdevices/c:/DxO/DxO PureRAW 6\n'
            for exe, want in ((r'C:\DxO\DxO PureRAW 6\PureRAWv6.exe', win), ('c:/DxO/DxO PureRAW 6/purerawv6.EXE', win),
                              (f'{own}/PureRAWv6.exe', f'{own}\n'), (r'D:\DxO\DxO PureRAW 6\PureRAWv6.exe', ''),
                              (r'C:\DxO\DxO PureRAW 6\setup.exe', ''), (r'C:\Adobe\Lightroom.exe', ''), ('PureRAWv6.exe', '')):
                self.assertEqual(self.run_sh(f"aw_pureraw_folder '{exe}'", t), (want, []), exe)


if __name__ == '__main__':
    unittest.main()
