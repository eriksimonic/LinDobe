"""Where vkd3d-proton keeps its shader cache (bin/env.sh): on C: in a prefix without a Z: drive."""
import os, pathlib, subprocess, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ON_C = 'C:\\ProgramData\\LinDobe\\shaders'


class ShaderCache(unittest.TestCase):
    def cache_path(self, drives, own=None):
        """drives: the prefix's drive letters, None for no prefix yet -> (cache path, its folder on C: exists)"""
        with tempfile.TemporaryDirectory() as t:
            home = pathlib.Path(t) / 'lindobe'; prefix = home / 'prefix'; home.mkdir()
            if drives is not None:
                (prefix / 'drive_c').mkdir(parents=True); (prefix / 'dosdevices').mkdir()
                for letter, target in drives.items(): (prefix / 'dosdevices' / letter).symlink_to(target)
            env = {'PATH': os.environ['PATH'], 'HOME': t, 'LINDOBE_HOME': str(home)}
            if own: env['VKD3D_SHADER_CACHE_PATH'] = own
            r = subprocess.run(['bash', '-c', 'source "$1/bin/env.sh" >/dev/null; printf %s "$VKD3D_SHADER_CACHE_PATH"',
                                'x', str(ROOT)], capture_output=True, text=True, env=env)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(prefix.exists(), drives is not None)   # env.sh must not start a prefix
            return r.stdout.replace(str(home), 'HOME'), (prefix / 'drive_c/ProgramData/LinDobe/shaders').is_dir()

    def test_with_z(self):
        self.assertEqual(self.cache_path({'c:': '../drive_c', 'z:': '/'}), ('HOME/cache/shaders', False))

    def test_without_z(self):
        self.assertEqual(self.cache_path({'c:': '../drive_c'}), (ON_C, True))

    def test_no_prefix_yet(self):
        self.assertEqual(self.cache_path(None), ('HOME/cache/shaders', False))

    def test_own_path_stays(self):
        self.assertEqual(self.cache_path({'c:': '../drive_c'}, own='D:\\cache'), ('D:\\cache', False))


if __name__ == '__main__':
    unittest.main()
