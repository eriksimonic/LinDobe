"""What `lindobe premiere` says when Adobe finds no graphics card to compute with: made-up computers, no driver is asked."""
import importlib.util, os, pathlib, subprocess, tempfile, types, unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
OLD, NEW, DECK = 80003, 110000, 100303


class Compute(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory(); self.addCleanup(t.cleanup); self.dir = pathlib.Path(t.name)
        spec = importlib.util.spec_from_file_location('gpu_info', ROOT / 'scripts/gpu-info.py')
        self.info = importlib.util.module_from_spec(spec); spec.loader.exec_module(self.info)

    def computer(self, cards, system='ID=cachyos\nID_LIKE=arch\n', chips=(), drivers=(), makers='', code=0, kfd=0o666, nvidia=False):
        """a computer with these cards (PCI numbers: maker or maker:card), AMD chips, OpenCL drivers and makers that have a device"""
        root = pathlib.Path(tempfile.mkdtemp(dir=self.dir)); self.info.installed = lambda: list(drivers)
        for i, card in enumerate(cards):
            maker, _, number = card.partition(':'); device = root / f'sys/class/drm/card{i}/device'
            self.write(device / 'vendor', f'{maker}\n'); self.write(device / 'device', f'{number or "0x9a49"}\n')
        for i, chip in enumerate((0, *chips)): self.write(root / f'sys/class/kfd/kfd/topology/nodes/{i}/properties', f'gfx_target_version {chip}\n')
        self.write(root / 'etc/os-release', system)
        if nvidia: self.write(root / 'proc/driver/nvidia/version', 'NVRM version')
        if kfd is not None: self.write(root / 'dev/kfd', ''); (root / 'dev/kfd').chmod(kfd)

        def run(*args, **kw):
            if code is None: raise subprocess.TimeoutExpired('driver', 10)
            return types.SimpleNamespace(returncode=code, stdout=makers, stderr='')
        self.info.subprocess = types.SimpleNamespace(run=run, TimeoutExpired=subprocess.TimeoutExpired)
        return str(root)

    def write(self, path, text): path.parent.mkdir(parents=True, exist_ok=True); path.write_text(text)

    def says(self, *args, app='premiere', flatpak=False, **kw): return self.info.compute(app, self.computer(*args, **kw), flatpak)

    def test_silent_when_all_is_well(self):
        self.assertEqual(self.says(['0x8086', '0x10de'], nvidia=True), '')                       # CUDA
        self.assertEqual(self.says(['0x1002'], chips=[NEW], drivers=['amdocl64.icd'], makers='Advanced Micro Devices, Inc.\n'), '')
        self.assertEqual(self.says(['0x8086'], drivers=['intel.icd'], makers='Intel(R) Corporation\n'), '')
        self.assertEqual(self.says(['0x1002'], chips=[NEW], code=None), '')                      # a driver that hangs or crashes: unknown
        self.assertEqual(self.says(['0x1002'], chips=[NEW], code=-11), '')

    def test_missing_driver_is_named_as_the_system_calls_it(self):
        text = self.says(['0x1002'], chips=[NEW])
        for part in "Premiere can't start", 'only offer Exit', 'install rocm-opencl-runtime.', "LinDobe's Flatpak": self.assertIn(part, text)
        self.assertIn('install rocm-opencl.', self.says(['0x1002'], chips=[DECK], system='ID=nobara\nID_LIKE="rhel centos fedora"\n'))
        self.assertIn('install intel-opencl.', self.says(['0x8086'], system='ID=fedora\n'))
        self.assertIn('install intel-opencl-icd.', self.says(['0x8086'], system='ID=linuxmint\nID_LIKE="ubuntu debian"\n'))
        self.assertIn('install intel-opencl.', self.says(['0x8086'], system='ID="opensuse-tumbleweed"\nID_LIKE="opensuse suse"\n'))
        self.assertIn("AMD's repository", self.says(['0x1002'], chips=[NEW], system='ID=ubuntu\nID_LIKE=debian\n'))
        self.assertIn("NVIDIA's own driver", self.says(['0x10de']))                              # nouveau
        self.assertIn('No card was found', self.says([]))

    def test_mesa_does_not_count(self):
        self.assertIn('install rocm-opencl-runtime', self.says(['0x1002'], chips=[NEW], drivers=['rusticl.icd'], makers='Mesa/X.org\n'))

    def test_amd_driver_without_a_card(self):
        old = self.says(['0x1002'], chips=[OLD]); self.assertIn('older (gfx803)', old); self.assertNotIn('install', old)
        self.assertNotIn('older', self.says(['0x1002'], chips=[OLD, NEW]))                       # an old card beside a new processor
        amd = dict(chips=[NEW], drivers=['amdocl64_70204_93.icd'])
        self.assertIn('not /dev/kfd', self.says(['0x1002'], kfd=None, **amd)); self.assertIn('finds no card', self.says(['0x1002'], **amd))
        if os.getuid(): self.assertRegex(self.says(['0x1002'], kfd=0, **amd), r'sudo usermod -aG \S+ \$USER$')

    def test_other_apps_and_the_flatpak(self):
        self.assertIn("Media Encoder can't start", self.says(['0x8086'], app='encoder'))
        text = self.says(['0x8086'], app='aftereffects')
        self.assertIn('After Effects will render on the processor', text); self.assertNotIn('Exit', text)
        inside = self.says(['0x8086'], drivers=['amdocl64.icd', 'intel.icd'], flatpak=True, system='ID=org.gnome.Platform\n')
        self.assertIn('finds no card', inside); self.assertNotIn('Flatpak', inside); self.assertNotIn('install', inside)

    def test_older_intel_chips_need_the_older_driver(self):
        for number, name in (('0x5917', 'Kaby Lake'), ('0x1916', 'Skylake'), ('0x1616', 'Broadwell'), ('0x3e9b', 'Coffee Lake'),
                             ('0x9b41', 'Comet Lake'), ('0x87ca', 'Amber Lake'), ('0x8a52', 'Ice Lake')):
            for drivers in [], ['intel.icd']:   # Intel's current driver doesn't help
                text = self.says([f'0x8086:{number}'], drivers=drivers)
                self.assertIn(f'This Intel chip ({name})', text); self.assertTrue(text.endswith('lindobe setup')); self.assertNotIn('Flatpak', text)
        text = self.says(['0x8086:0x5917'], drivers=['intel.icd'], flatpak=True)
        self.assertTrue(text.endswith(': flatpak run --command=lindobe io.github.le_birnes.LinDobe setup'), text)
        for card in '0x8086:0x9a49', '0x8086:0xa7a0', '0x8086:0x56a0', '0x8086:0x3185', '0x1002:0x5917', '0x8086':   # newer, Atom, not Intel's
            self.assertEqual(self.info.older_intel(self.computer([card]) + '/sys'), '')
        self.assertEqual(self.info.older_intel(self.computer(['0x1002:0x7550', '0x8086:0x3e92']) + '/sys'), 'Coffee Lake')

    def test_setup_is_not_named_again_once_the_older_driver_is_there(self):
        self.addCleanup(os.environ.pop, 'OCL_ICD_FILENAMES', None); os.environ['OCL_ICD_FILENAMES'] = '/x/libigdrcl_legacy1.so'
        text = self.says(['0x8086:0x5917'], drivers=['intel.icd']); self.assertIn('finds no card', text); self.assertNotIn('setup', text)

    def test_the_older_driver_reaches_the_apps(self):
        home = self.dir / 'home'; driver = home / 'deps/intel-opencl/libigdrcl_legacy1.so'

        def env(**more):
            kept = {k: v for k, v in os.environ.items() if k not in ('OCL_ICD_FILENAMES', 'LD_LIBRARY_PATH')}
            return subprocess.run(['bash', '-c', '. "$1"; echo "${OCL_ICD_FILENAMES-none} ${LD_LIBRARY_PATH-none}"', '-', ROOT / 'bin/env.sh'],
                                  env={**kept, 'LINDOBE_HOME': str(home), **more}, capture_output=True, text=True).stdout.strip()
        self.assertEqual(env(), 'none none')
        self.write(driver, ''); self.assertEqual(env(), f'{driver} {driver.parent}')
        self.assertEqual(env(LD_LIBRARY_PATH='/mine'), f'{driver} {driver.parent}:/mine')
        self.assertEqual(env(OCL_ICD_FILENAMES='/other.so'), '/other.so none')                     # the user's own choice counts


if __name__ == '__main__': unittest.main()
