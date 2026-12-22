"""Drive letters for mounted disks (bin/drives.sh), as setup-prefix.sh runs it: under set -euo pipefail."""
import os, pathlib, subprocess, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class Drives(unittest.TestCase):
    def run_map(self, mounts, flatpak=False, times=1):
        """mounts: (root, mount point) pairs of a made-up mountinfo -> (exit code, {letter: target})"""
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); (t / 'prefix/dosdevices').mkdir(parents=True)
            (t / 'mountinfo').write_text(''.join(f'{n} 1 8:{n} {root} {mnt} rw - ext4 /dev/x rw\n'
                                                 for n, (root, mnt) in enumerate(mounts, 20)))
            if flatpak: (t / 'info').touch()
            # the mount points do not exist here: a "[" that says yes to -d/-r/-x keeps the rest of the code as it is
            script = ('set -euo pipefail; source "$1/bin/drives.sh"\n'
                      '[() { case "$1" in -d|-r|-x) return 0 ;; esac; builtin [ "$@"; }\n' + 'aw_map_drives\n' * times)
            r = subprocess.run(['bash', '-c', script, 'x', str(ROOT)], capture_output=True, text=True, env=dict(
                os.environ, USER='u', WINEPREFIX=str(t / 'prefix'), AW_MOUNTINFO=str(t / 'mountinfo'),
                AW_FLATPAK_INFO=str(t / 'info')))
            return r.returncode, {p.name: os.readlink(p) for p in (t / 'prefix/dosdevices').iterdir()}

    def test_first_letter_does_not_stop_setup(self):
        self.assertEqual(self.run_map([('/', '/run/media/u/Work')]), (0, {'d:': '/run/media/u/Work'}))

    def test_several_disks_and_a_space(self):
        self.assertEqual(self.run_map([('/', '/mnt/a'), ('/', r'/media/u/My\040Disk')], times=2),
                         (0, {'d:': '/media/u/My Disk', 'e:': '/mnt/a'}))

    def test_flatpak_mnt_folder_is_no_disk(self):
        self.assertEqual(self.run_map([('/mnt', '/mnt'), ('/@/mnt', '/mnt')], flatpak=True), (0, {}))

    def test_flatpak_disk_on_mnt(self):
        self.assertEqual(self.run_map([('/', '/mnt')], flatpak=True), (0, {'d:': '/mnt'}))


if __name__ == '__main__':
    unittest.main()
