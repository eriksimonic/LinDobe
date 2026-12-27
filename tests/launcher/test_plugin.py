"""scripts/plugin.py: reading plug-in packages, the question, and what Adobe's installer answers (a stub here)."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
UPIA = 'drive_c/Program Files/Common Files/Adobe/Adobe Desktop Common/RemoteComponents/UPI/UnifiedPluginInstallerAgent'

# Wine: the question window (ask.exe) and Adobe's installer. Everything they are given goes to calls.jsonl.
WINE = '''#!/usr/bin/python3
import json, os, sys
state, args = os.environ['STATE'], sys.argv[1:]
def log(*what):
    with open(state + '/calls.jsonl', 'a') as f: f.write(json.dumps(what) + '\\n')
if args[0].endswith('ask.exe'):
    if os.environ.get('NO_WINDOW'): sys.exit(3)
    for line in sys.stdin:
        log('window', *line.rstrip('\\n').split('\\t'))
        if line.startswith('ask\\t'): print(os.environ.get('ANSWER', 'yes'), flush=True)
    sys.exit(0)
path = args[-1].replace('C:\\\\windows', os.environ['WINEPREFIX'] + '/drive_c/windows').replace('\\\\', '/')
log('installer', os.getcwd(), *args, open(path, 'rb').read(2).decode() if args[1] == '/install' else '')
if os.environ.get('LEFTOVER') and os.fork() == 0:   # a helper that keeps the output open
    os.setsid(); os.execv('/usr/bin/sleep', ['sleep', '20'])
print(os.environ.get('SAYS', 'Installation Successful for extension with file path = x for all users').replace('|', '\\r\\n'))
'''
CEP = '''<?xml version="1.0"?>
<ExtensionManifest Version="5.0" ExtensionBundleId="com.example.x" ExtensionBundleVersion="5.12.2" ExtensionBundleName="Body &amp; movin">
 <ExecutionEnvironment><HostList><Host Name="AEFT" Version="[13.0,99.9]"/><Host Name="AEFX" Version="[13.0,99.9]"/>
 <!-- <Host Name="ILST" Version="[18.0,18.9]" /> --></HostList></ExecutionEnvironment></ExtensionManifest>'''
MXI = '''<macromedia-extension name="Old one" version="2.0"><products><product familyname="Photoshop" version="16"/></products></macromedia-extension>'''


class Plugin(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix='lindobe-plugin-')
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.prefix = self.root / 'wine prefix'
        (self.prefix / UPIA).mkdir(parents=True)
        (self.prefix / UPIA / 'UnifiedPluginInstallerAgent.exe').touch()
        (self.root / 'home').mkdir()
        (self.root / 'home/ask.exe').touch()
        (self.root / 'bin').mkdir()
        for name, text in (('wine', WINE), ('notify-send', '#!/bin/sh\necho "$@" >> "$STATE/notices"\n')):
            (self.root / 'bin' / name).write_text(text)
            (self.root / 'bin' / name).chmod(0o755)
        self.env = dict(os.environ, STATE=str(self.root), WINEPREFIX=str(self.prefix), LINDOBE_HOME=str(self.root / 'home'),
                        LINDOBE_SRC=str(ROOT), PATH=f'{self.root}/bin:/usr/bin:/bin')

    def package(self, name, files):
        path = self.root / name
        path.parent.mkdir(exist_ok=True)
        with zipfile.ZipFile(path, 'w') as z:
            for file, text in files.items(): z.writestr(file, text)
        return str(path)

    def ccx(self, file='panel.ccx', /, **changes):
        manifest = {'id': 'com.example.y', 'name': 'My Panel', 'version': '1.0.0', 'host': {'app': 'PS', 'minVersion': '24.0.0'}}
        return self.package(file, {'manifest.json': json.dumps(dict(manifest, **changes))})

    def plugin(self, *args, **env):
        return subprocess.run(['/usr/bin/python3', '-B', str(ROOT / 'scripts/plugin.py'), *args], env=dict(self.env, **env),
                              text=True, capture_output=True, stdin=subprocess.DEVNULL, timeout=15)

    def calls(self, kind):
        log = self.root / 'calls.jsonl'
        return [c[1:] for c in map(json.loads, log.read_text().splitlines()) if c[0] == kind] if log.exists() else []

    def test_asks_then_installs_a_copy_with_a_plain_name(self):
        path = self.package('Más & more/Bodymovin (1) + x.ZXP', {'CSXS/manifest.xml': CEP})
        result = self.plugin(path)
        self.assertEqual(result.returncode, 0, result.stderr)
        ask, work, done = self.calls('window')
        self.assertEqual(ask[:2], ['ask', 'Install the plug-in “Body & movin”?'])
        self.assertIn('Version 5.12.2, for After Effects.', ask[2])
        self.assertIn('File: Bodymovin (1) + x.ZXP', ask[2])
        self.assertEqual((ask[3], work[0], done[:2]), ('Install', 'work', ['done', '“Body & movin” is installed']))
        self.assertIn('If After Effects is open, close it and start it again.', done[2])
        folder, program, command, copy, start = self.calls('installer')[0]
        self.assertEqual((folder, program, command, start),
                         (str(self.prefix / UPIA), 'UnifiedPluginInstallerAgent.exe', '/install', 'PK'))
        self.assertRegex(copy, r'^C:\\windows\\temp\\lindobe-\w+\\plugin\.zxp$')
        self.assertEqual(list((self.prefix / 'drive_c/windows/temp').iterdir()), [])   # the copy is gone

    def test_nothing_is_installed_without_a_yes(self):
        self.assertEqual(self.plugin(self.ccx(), ANSWER='no').returncode, 0)
        self.assertEqual(self.plugin(self.ccx(), ANSWER='').returncode, 1)          # the window ended without an answer
        self.assertEqual(self.plugin(self.ccx(), NO_WINDOW='1').returncode, 1)
        self.assertEqual(self.calls('installer'), [])
        self.assertIn('lindobe plugin FILE', (self.root / 'notices').read_text())   # told where nobody reads a terminal

    def test_yes_asks_nothing(self):
        result = self.plugin('--yes', self.ccx())
        self.assertEqual((result.returncode, self.calls('window'), len(self.calls('installer'))), (0, [], 1))
        self.assertIn('“My Panel” is installed. If Photoshop is open', result.stdout)

    def test_a_failure_after_adobes_success_line_is_a_failure(self):
        says = 'Installation Successful for extension with file path = x for all users|Failed to install, status = -506!'
        result = self.plugin(self.ccx(), SAYS=says)
        self.assertEqual(result.returncode, 1)
        self.assertEqual(self.calls('window')[-1], ['failed', '“My Panel” could not be installed',
                         r"This version of it is installed already.\n\nAdobe's installer says: status -506"])

    def test_reasons(self):
        reasons = {-411: 'None of your Adobe apps can use it. It is made for Photoshop 24.0 or newer.', -267: 'The package is damaged',
                   -402: 'not signed', -652: 'licence', -9999: 'no reason that LinDobe knows'}
        for status, text in reasons.items():
            with self.subTest(status=status):
                result = self.plugin('--yes', self.ccx(), SAYS=f'Failed to install, status = {status}!')
                self.assertEqual(result.returncode, 1)
                self.assertIn(text, result.stderr)
                self.assertIn(f'status {status}', result.stderr)
        self.assertIn('did not say that it worked', self.plugin('--yes', self.ccx(), SAYS='Hello').stderr)

    def test_unreadable_packages_never_reach_the_installer(self):
        whole = Path(self.ccx('whole.ccx')).read_bytes()
        (self.root / 'half.ccx').write_bytes(whole[:60])
        (self.root / 'text.txt').write_text('x')
        for path, text in ((self.root / 'half.ccx', 'cannot be read'), (self.root / 'text.txt', 'end in .ccx or .zxp'),
                           (self.root / 'none.ccx', 'does not exist'), (self.package('empty.zxp', {'readme.txt': 'x'}), 'not a plug-in package'),
                           (self.package('list.ccx', {'manifest.json': '[1]'}), 'cannot be read'),
                           (self.package('bad.zxp', {'CSXS/manifest.xml': '<a>'}), 'cannot be read'),
                           (self.package('huge.ccx', {'manifest.json': ' ' * 2**21 + '{}'}), 'cannot be read')):
            with self.subTest(path=str(path)):
                result = self.plugin('--yes', str(path))
                self.assertEqual(result.returncode, 1)
                self.assertIn(text, result.stderr)
        self.assertEqual(self.calls('installer'), [])

    def test_several_packages_and_odd_manifests(self):
        paths = [self.ccx('a.ccx', name='A\tB\n\x1b[31mred ' + 'x' * 200, host=[{'app': 'PS'}, {'app': 'ID', 'minVersion': '18.0'}]),
                 self.ccx('b.ccx', name={'default': 'Localised', 'de': 'Übersetzt'}, host={'app': 'premierepro', 'minVersion': '25.0'}),
                 self.package('c.zxp', {'old.mxi': MXI}), str(self.root / 'none.zxp')]
        result = self.plugin(*paths)
        self.assertEqual(result.returncode, 1)   # one of them is missing
        questions = [call for call in self.calls('window') if call[0] == 'ask']
        self.assertRegex(questions[0][1], r'^Install the plug-in “A B \[31mred x+…”\?$')
        self.assertIn('for Photoshop and InDesign.', questions[0][2])
        self.assertEqual([q[1] for q in questions[1:]], ['Install the plug-in “Localised”?', 'Install the plug-in “Old one”?'])
        self.assertIn('for Premiere Pro.', questions[1][2])
        self.assertEqual(len(self.calls('installer')), 3)
        self.assertEqual(self.calls('window')[-1][0], 'failed')

    def test_a_helper_that_stays_does_not_hold_the_command(self):
        self.assertEqual(self.plugin('--yes', self.ccx(), LEFTOVER='1').returncode, 0)

    def test_missing_installer(self):
        (self.prefix / UPIA / 'UnifiedPluginInstallerAgent.exe').unlink()
        self.assertIn('comes with Creative Cloud', self.plugin('--yes', self.ccx()).stderr)

    def test_list_and_remove(self):
        table = '| Status                        Extension Name                         Version|=========  ====  ====|'
        says = ('0 extension installed for Audition (ver 27.0.0)' + table + '|1 extension installed for After Effects (ver 27.0.0)' + table +
                ' Enabled    bodymovin                                                   5.12.2||2 extensions installed for Photoshop 2027 64 (ver 28.0.0)' +
                table + ' Enabled    My Second Panel                                     1.0.0| Disabled   Other                1.1|')
        self.assertEqual(self.plugin('list', SAYS=says).stdout.splitlines(),
                         ['bodymovin 5.12.2, for After Effects 27.0.0', 'My Second Panel 1.0.0, for Photoshop 2027',
                          'Other 1.1, for Photoshop 2027 (disabled)'])
        self.assertEqual(self.plugin('list', SAYS='0 extension installed for Others').stdout, 'No plug-ins are installed.\n')
        result = self.plugin('remove', 'My Second Panel', SAYS='Removing My Second Panel|Removal Successful')
        self.assertEqual((result.returncode, self.calls('installer')[-1][2:4]), (0, ['/remove', 'My Second Panel']))
        result = self.plugin('remove', 'x', SAYS='Removing x|Failed to remove x, status = -406')
        self.assertEqual(result.returncode, 1)
        self.assertIn('lindobe plugin list', result.stderr)


if __name__ == '__main__':
    unittest.main()
