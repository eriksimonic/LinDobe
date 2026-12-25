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
            self.assertEqual(log, [f'regedit /S Z:{ROOT}/config/pureraw.reg'])

    def test_settings_again_after_a_failure(self):
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); (t / 'user.reg').touch()
            self.run_sh('aw_pureraw_settings', t, wine='return 1')
            self.assertEqual(len(self.run_sh('aw_pureraw_settings', t)[1]), 1)

    def test_only_purerawv6(self):
        keys = [l for l in (ROOT / 'config/pureraw.reg').read_text().splitlines() if l.startswith('[')]
        self.assertEqual(len(keys), 2)
        for key in keys: self.assertIn('\\AppDefaults\\PureRAWv6.exe\\', key)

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
