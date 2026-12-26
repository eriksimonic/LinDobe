"""The desktop's file dialogs and file manager, or Wine's (bin/files.sh), under set -euo pipefail."""
import os, pathlib, subprocess, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
DESKTOP = "Open and Save dialogs: your desktop's. Show in Explorer: your desktop's file manager.\n"
WINE = "Open and Save dialogs: Wine's. Show in Explorer: Wine's explorer.\n"
NEW = "Open and Save dialogs: Wine's. Show in Explorer: your desktop's file manager.\n"


class Files(unittest.TestCase):
    def run_files(self, *calls, fails=False):
        """A registry of two files, one for each value -> (exit code, last line of output)"""
        script = ('set -euo pipefail; source "$1/bin/files.sh"\n'
                  'wine() { local v=$REG/$5; case "$2" in\n'
                  'add) [ -z "$FAILS" ] || return 1; echo "$7" > "$v" ;;\n'
                  r'query) [ -f "$v" ] || return 1; printf "\n%s\n    %s    REG_SZ    %s\n" "$3" "$5" "$(cat "$v")" ;;' '\n'
                  'esac; }\n' + '\n'.join(calls))
        with tempfile.TemporaryDirectory() as t:
            r = subprocess.run(['bash', '-c', script, 'x', str(ROOT)], capture_output=True, text=True,
                               env=dict(os.environ, REG=t, WINEPREFIX=t, FAILS='x' if fails else ''))
        return r.returncode, ''.join(r.stdout.splitlines(True)[-1:])

    def test_an_existing_installation_keeps_wines(self):
        self.assertEqual(self.run_files('aw_files'), (0, WINE))
        self.assertEqual(self.run_files('aw_files_new_installation', 'aw_files'), (0, WINE))

    def test_a_new_installation_starts_with_the_desktops_file_manager(self):
        """and with Wine's dialogs; once: a later setup leaves the user's choice alone"""
        new = 'touch "$WINEPREFIX/.lindobe-files-new"'
        self.assertEqual(self.run_files(new, 'aw_files_new_installation', 'aw_files'), (0, NEW))
        self.assertEqual(self.run_files(new, 'aw_files_new_installation', 'aw_files desktop', 'aw_files_new_installation', 'aw_files'),
                         (0, DESKTOP))
        self.assertEqual(self.run_files(new, 'aw_files_new_installation', 'aw_files wine', 'aw_files_new_installation', 'aw_files'),
                         (0, WINE))

    def test_setup_marks_only_a_prefix_that_it_makes(self):
        line = [l for l in (ROOT / 'scripts/setup-prefix.sh').read_text().splitlines() if l.startswith('[ -f "$WINEPREFIX/system.reg" ]')]
        self.assertEqual(len(line), 1)
        for existing in (False, True):
            with tempfile.TemporaryDirectory() as t:
                prefix = pathlib.Path(t) / 'prefix'
                if existing: prefix.mkdir(); (prefix / 'system.reg').touch()
                subprocess.run(['bash', '-ec', 'wineboot() { :; }\n' + line[0]], env=dict(os.environ, WINEPREFIX=str(prefix)), check=True)
                self.assertEqual((prefix / '.lindobe-files-new').exists(), not existing)

    def test_modes(self):
        self.assertEqual(self.run_files('aw_files wine'), (0, WINE))
        self.assertEqual(self.run_files('aw_files wine', 'aw_files'), (0, WINE))
        self.assertEqual(self.run_files('aw_files wine', 'aw_files desktop', 'aw_files'), (0, DESKTOP))

    def test_errors(self):
        self.assertEqual(self.run_files('aw_files other'), (2, ''))
        self.assertEqual(self.run_files('aw_files wine', fails=True), (1, ''))
        # setup goes on, the next one tries again
        self.assertEqual(self.run_files('touch "$WINEPREFIX/.lindobe-files-new"', 'aw_files_new_installation',
                                        'ls "$WINEPREFIX/.lindobe-files-new" | wc -l', fails=True), (0, '1\n'))


if __name__ == '__main__':
    unittest.main()
