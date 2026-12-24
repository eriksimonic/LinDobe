"""Segoe UI in the prefix: the stand-in LinDobe brings, and the real fonts replacing it (bin/fonts.sh, #197)."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
NAMES = {'segoeui.ttf', 'segoeuib.ttf', 'segoeuil.ttf', 'segoeuisl.ttf', 'seguisb.ttf'}


class FontTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix='lindobe-fonts-')
        self.addCleanup(temporary.cleanup)
        self.fonts = Path(temporary.name) / 'prefix/drive_c/windows/Fonts'
        self.windows = Path(temporary.name) / 'Windows Fonts'
        self.fonts.mkdir(parents=True)
        self.windows.mkdir()

    def sh(self, command, *args):
        return subprocess.run(['bash', '-euo', 'pipefail', '-c', f'source "$LINDOBE_SRC/bin/fonts.sh"; {command}', 'sh', *map(str, args)],
                              env=dict(os.environ, LINDOBE_SRC=str(ROOT), WINEPREFIX=str(self.fonts.parents[2])),
                              check=True, timeout=20)

    def test_stand_in_is_made_from_the_included_font(self):
        self.sh('aw_make_segoe_ui')
        self.assertEqual({p.name for p in self.fonts.iterdir()}, NAMES)
        self.assertIn('Segoe UI'.encode('utf-16-be'), (self.fonts / 'segoeui.ttf').read_bytes())

    def test_windows_fonts_replace_the_stand_in_only(self):
        self.sh('aw_make_segoe_ui')
        (self.fonts / 'arial.ttf').write_text('mine')
        (self.windows / 'SegoeUI.TTF').write_text('real')
        (self.windows / 'arial.ttf').write_text('other')
        self.sh('aw_copy_windows_fonts "$1"', self.windows)
        self.assertEqual((self.fonts / 'SegoeUI.TTF').read_text(), 'real')
        self.assertFalse((self.fonts / 'segoeui.ttf').exists())
        self.assertEqual((self.fonts / 'arial.ttf').read_text(), 'mine')       # fonts already there stay
        self.assertTrue((self.fonts / 'segoeuib.ttf').exists())                # no real one given: keep the stand-in


if __name__ == '__main__':
    unittest.main()
