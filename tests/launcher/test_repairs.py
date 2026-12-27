"""What the launcher puts right at a start: font paths from the Flatpak (bin/fonts.sh), a graphics card that Adobe turned
off (bin/gpu-retry.sh), an older build of DXVK (bin/dxvk.sh), and no links into a runtime that Wine can write to
(scripts/setup-prefix.sh)."""
import os, pathlib, subprocess, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SYSTEM = r'''WINE REGISTRY Version 2

[Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts] 1
"Arial (TrueType)"="arial.ttf"
"Tahoma (TrueType)"="Z:\\app\\adobewine\\runtime\\share\\wine\\fonts\\tahoma.ttf"
"Webdings (TrueType)"="\\??\\unix\\app\\lindobe\\runtime\\share\\wine\\fonts\\webdings.ttf"
"Missing (TrueType)"="Z:\\app\\lindobe\\runtime\\share\\wine\\fonts\\missing.ttf"

[Software\\Other] 1
"Tahoma"="Z:\\app\\adobewine\\runtime\\share\\wine\\fonts\\tahoma.ttf"
'''
USER = r'''WINE REGISTRY Version 2

[Software\\Wine\\Fonts\\External Fonts] 1
"Tahoma (TrueType)"="Z:\\app\\adobewine\\runtime\\share\\wine\\fonts\\tahoma.ttf"
'''


class Repairs(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix='lindobe-repairs-')
        self.addCleanup(temporary.cleanup)
        self.prefix = pathlib.Path(temporary.name) / 'prefix'
        self.log = pathlib.Path(temporary.name) / 'log'
        self.fonts = self.prefix / 'drive_c/windows/Fonts'
        self.fonts.mkdir(parents=True)

    def sh(self, command, **env):
        self.log.write_text('')
        r = subprocess.run(['bash', '-euo', 'pipefail', '-c',
                            'for f in fonts gpu-retry dxvk; do source "$1/bin/$f.sh"; done\n'
                            'wine() { (IFS="|"; echo "$*") >> "$LOG"; }\n' + command, 'sh', str(ROOT)],
                           env=dict(os.environ, WINEPREFIX=str(self.prefix), LOG=str(self.log), **env),
                           capture_output=True, text=True, timeout=20)
        self.assertEqual(r.returncode, 0, r.stderr)
        return r.stdout, self.log.read_text().splitlines()

    @unittest.skipIf(os.path.exists('/.flatpak-info'), 'nothing to do in the Flatpak')
    def test_fonts_of_the_flatpak(self):
        for name in ('Tahoma.ttf', 'webdings.ttf'): (self.fonts / name).touch()
        (self.prefix / 'system.reg').write_text(SYSTEM)
        (self.prefix / 'user.reg').write_text(USER)
        key = r'HKLM\Software\Microsoft\Windows NT\CurrentVersion\Fonts'
        out, calls = self.sh('aw_fix_flatpak_fonts')
        self.assertEqual(calls, [f'reg|add|{key}|/v|Tahoma (TrueType)|/t|REG_SZ|/d|tahoma.ttf|/f',
                                 f'reg|add|{key}|/v|Webdings (TrueType)|/t|REG_SZ|/d|webdings.ttf|/f',
                                 r'reg|delete|HKCU\Software\Wine\Fonts\External Fonts|/v|Tahoma (TrueType)|/f'])
        self.assertIn('repaired 3', out)

    def test_other_fonts_stay(self):
        (self.prefix / 'system.reg').write_text(SYSTEM.replace('app', 'opt'))
        self.assertEqual(self.sh('aw_fix_flatpak_fonts'), ('', []))

    def test_graphics_card_is_tried_again(self):
        folder = self.prefix / 'drive_c/users/me/AppData/Roaming/Adobe/CameraRaw/GPU/Adobe Photoshop Lightroom Classic'
        folder.mkdir(parents=True)
        source = self.prefix / 'source'; source.mkdir(); (source / 'VERSION').write_text('1.0\n')
        def start(**env): return self.sh('aw_retry_gpu', LINDOBE_SRC=str(source), **env)[0]
        for name in ('TempDisableGPU2', 'TempDisableGPU3'):
            flag = folder / name
            self.assertEqual(start(), '')
            flag.touch(); start(LINDOBE_RETRY_GPU='0'); self.assertTrue(flag.exists())
            self.assertIn('Trying it again', start()); self.assertFalse(flag.exists())
            flag.touch()                                                                   # failed again
            for _ in range(2): self.assertIn('twice in a row', start()); self.assertTrue(flag.exists())
            self.assertIn('Trying', start(LINDOBE_RETRY_GPU='1')); self.assertFalse(flag.exists())
            start(); flag.touch(); start(); self.assertFalse(flag.exists())                # worked in between
            flag.touch(); start(); self.assertTrue(flag.exists())
            (source / 'VERSION').write_text(name); start(); self.assertFalse(flag.exists())  # a new version
            start()

    @unittest.skipIf(os.geteuid() == 0, 'root may write everywhere')
    def test_a_folder_that_cannot_be_written(self):
        folder = self.prefix / 'drive_c/users/me/AppData/Roaming/Adobe/CameraRaw/GPU/Adobe Photoshop Camera Raw'
        folder.mkdir(parents=True); (folder / 'TempDisableGPU2').touch(); folder.chmod(0o555)
        self.addCleanup(folder.chmod, 0o755)
        self.assertEqual(self.sh('true && aw_retry_gpu; echo on', LINDOBE_SRC=str(self.prefix)), ('on\n', []))

    def test_the_retry_comes_before_the_steps_that_can_start_wine(self):
        lines = (ROOT / 'bin/lindobe').read_text().splitlines()
        retry = lines.index('[ "$(aw_server_state)" = none ] && aw_retry_gpu')
        for step in ('follow_desktop_dpi', 'aw_follow_theme', 'aw_fix_flatpak_fonts', 'aw_pureraw_settings'):
            self.assertLess(retry, lines.index(step), step)

    def test_dxvk_follows_the_package(self):
        source, home = self.prefix / 'source', self.prefix / 'home'
        package, windows = source / 'lib/adobewine-gpu/x64', self.prefix / 'drive_c/windows/system32'
        package.mkdir(parents=True); windows.mkdir()
        mine = lambda text, version='v3.1.1+': f'MZ\0{version}\0v14.0.0\0DXVK_SWAPCHAIN_LIMIT\0{text}'.encode()
        def start():
            out, _ = self.sh('true && aw_follow_dxvk; echo on', LINDOBE_SRC=str(source), LINDOBE_HOME=str(home))
            self.assertEqual(sorted(f.name for f in windows.iterdir()), ['d3d11.dll', 'dxgi.dll'])
            return (windows / 'd3d11.dll').read_bytes(), out
        (windows / 'dxgi.dll').write_bytes(b'MZ\0v3.1.1\0v14.0.0\0')
        old = windows / 'd3d11.dll'
        for text in (mine('old'), b'MZ\0v3.1.1\0somebody else\'s DXVK'):    # a package without the file
            old.write_bytes(text); self.assertEqual(start(), (text, 'on\n'))
        (package / 'd3d11.dll').write_bytes(mine('new'))
        self.assertEqual(start(), (text, 'on\n'))                          # somebody else's stays
        old.write_bytes(mine('old')); found, out = start()
        self.assertEqual(found, mine('new')); self.assertIn('Renewed', out)
        self.assertEqual(start(), (mine('new'), 'on\n'))                   # nothing to do any more
        (package / 'd3d11.dll').write_bytes(mine('newer', 'v3.2.1+'))      # needs its own dxgi.dll: setup's work
        self.assertEqual(start(), (mine('new'), 'on\n'))
        built = home / 'deps/adobewine-gpu/x64'; built.mkdir(parents=True)  # one that the user built with the script
        (built / 'd3d11.dll').write_bytes(mine('built')); (built / 'd3d12core.dll').touch()
        self.assertEqual(start()[0], mine('built'))

    def test_no_links_into_a_writable_runtime(self):
        line = [l for l in (ROOT / 'scripts/setup-prefix.sh').read_text().splitlines() if l.startswith('if [ "${LINDOBE_LINK_DLLS')]
        self.assertEqual(len(line), 1)
        runtime = self.prefix / 'runtime'; (runtime / 'lib/wine').mkdir(parents=True)
        for wanted, writable, links in (('1', True, 'no'), ('1', False, 'yes'), ('0', False, 'no')):
            (runtime / 'lib/wine').chmod(0o755 if writable else 0o555)
            if not writable and os.access(runtime / 'lib/wine', os.W_OK): continue   # root
            out, _ = self.sh(line[0] + ' echo yes; else echo no; fi', LINDOBE_LINK_DLLS=wanted, LINDOBE_RUNTIME=str(runtime))
            self.assertEqual(out.strip(), links)


if __name__ == '__main__':
    unittest.main()
