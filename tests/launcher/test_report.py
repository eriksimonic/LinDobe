"""`lindobe report`: what a report says and leaves out, and the GitHub page it is sent with."""
import contextlib, importlib.util, io, os, pathlib, re, subprocess, sys, tempfile, unittest, urllib.parse

ROOT = pathlib.Path(__file__).resolve().parents[2]


def load(name):
    spec = importlib.util.spec_from_file_location(name.replace('-', '_'), ROOT / f'scripts/{name}.py')
    module = importlib.util.module_from_spec(spec); spec.loader.exec_module(module); return module


class Report(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory(); self.addCleanup(t.cleanup); self.dir = pathlib.Path(t.name)

    def report(self, log, *args):
        """a report about a run whose log has this text"""
        home = self.dir / 'someone'; data = home / 'data'; (data / 'logs').mkdir(parents=True, exist_ok=True)
        (data / 'logs/photoshop-20261226-120000.log').write_text(log.replace('HOME', str(home)))
        (self.dir / 'bin').mkdir(exist_ok=True)
        for name, text in ('wine', 'echo wine-test'), ('nvidia-smi', 'exit 1'):
            (self.dir / 'bin' / name).write_text(f'#!/bin/bash\n{text}\n'); (self.dir / 'bin' / name).chmod(0o755)
        env = {'PATH': f'{self.dir}/bin:/usr/bin:/bin', 'HOME': str(home), 'USER': 'someone', 'LINDOBE_HOME': str(data),
               'WINEPREFIX': str(data / 'prefix'), 'LANG': 'C.UTF-8'}
        out = subprocess.run([ROOT / 'scripts/report.sh', '--save-only', *args], env=env, capture_output=True, text=True, timeout=90)
        path = re.search(r'report saved: (.+)', out.stdout); self.assertTrue(path, out.stdout + out.stderr)
        return pathlib.Path(path[1]).read_text()

    def page(self, report, *args):
        url = load('report-page').page(report, 'someone/project', 'report-1.md', *args); self.assertLess(len(url), 3500)
        return {k: v[0] for k, v in urllib.parse.parse_qs(urllib.parse.urlsplit(url).query).items()}

    def test_contents(self):
        text = self.report('0024:err:x opened HOME/a file.psd\nUnhandled exception: page fault\nsent to a.b@example.org at 10.1.2.3\n'
                           'Authorization: Bearer abc\nlast line\n', '--note', 'saved a big file')
        self.assertIn('| App / command | photoshop |', text); self.assertIn('| Crash detected | yes |', text)
        self.assertIn('last line', text)
        order = [text.index(x) for x in ('saved a big file', '**GPUs**', '**Crash lines**', '**Memory**', 'Log tail')]
        self.assertEqual(order, sorted(order))
        self.assertRegex(text, r'\nVulkan: '); self.assertRegex(text, r'\nOpenCL')            # an answer, whatever it is
        for private in ('/someone/', 'a.b@example.org', '10.1.2.3', 'Bearer abc', os.uname().nodename + ' '):
            self.assertNotIn(private, text)

    def test_page(self):
        long = self.report(''.join(f'{i:04x}:err:module:import_dll Library "L" (needed by C:\\example.exe) not found\n' for i in range(300)),
                           '--note', 'it froze at 80 %, & then?')
        for args, hint in ((), 'report-1.md'), ((True,), 'clipboard'):
            page = self.page(long, *args)
            self.assertRegex(page['title'], r'^\[report\] photoshop: feedback on .'); self.assertEqual(page['labels'], 'report')
            self.assertIn('it froze at 80 %, & then?', page['body']); self.assertIn('**GPUs**', page['body'])
            self.assertIn(hint, page['body']); self.assertNotIn('import_dll', page['body'])
        for text in long.replace('it froze', 'it froze ' * 900), long.replace('**GPUs**\n```\n', '**GPUs**\n```\n' + 'a card\n' * 900):
            body = self.page(text)['body']; self.assertEqual(body.count('```') % 2, 0); self.assertIn('report-1.md', body)
        short = '| App / command | bridge |\n| Crash detected | yes |\n| Distribution | Example 1 |\n\n**Memory**\n\nlog'
        self.assertEqual(self.page(short), {'labels': 'report', 'title': '[report] bridge: crash on Example 1', 'body': short})

    def test_comment(self):
        """a report for a comment elsewhere: at most 10000 characters, whole lines, with the end of the log"""
        comment = load('report-page').comment; lines = [f'{i:04x}:err:module:import_dll Library "EXAMPLE.dll" (needed by x) not found\n' for i in range(400)]
        text = self.report(''.join(lines) * 2); self.assertEqual(comment('short'), 'short')
        for t in text, text + text: self.assertLess(len(comment(t)), 10000)
        short = comment(text) if len(text) > 9900 else comment(text.replace('```\n0', '```\n' + 'an older line\n' * 900 + '0'))
        self.assertTrue(short.startswith(text[:300])); self.assertTrue(short.endswith(text[-3000:]))
        self.assertRegex(short, r'</summary>\n\n```\n…\n(an older line|[0-9a-f]{4}:err:)')

    def test_amd(self):
        """what AMD's OpenCL needs, told from a made-up /sys: a Steam Deck and a card with a letter in its name"""
        amd = load('gpu-info').amd; kfd = self.dir / 'kfd'

        def says():
            with contextlib.redirect_stdout(io.StringIO()) as out: amd(str(self.dir), str(kfd))
            return out.getvalue()
        self.assertEqual(says(), '')
        for file, text in (('drm/card1/device/vendor', '0x1002\n'), ('kfd/kfd/topology/nodes/0/properties', 'cpu_cores_count 8\ngfx_target_version 0\n'),
                           ('kfd/kfd/topology/nodes/1/properties', 'simd_count 8\ngfx_target_version 100303\n'),
                           ('kfd/kfd/topology/nodes/2/properties', 'gfx_target_version 90010\n')):
            (self.dir / 'class' / file).parent.mkdir(parents=True); (self.dir / 'class' / file).write_text(text)
        self.assertEqual(says(), f'AMD compute: {kfd} missing, gfx1033 gfx90a\n')
        kfd.touch(); self.assertEqual(says(), f'AMD compute: {kfd} usable, gfx1033 gfx90a\n')
        if os.getuid(): kfd.chmod(0); self.assertEqual(says(), f'AMD compute: {kfd} no permission, gfx1033 gfx90a\n')

    def test_broken_driver(self):
        """a library that can't be loaded costs only its own lines"""
        (self.dir / 'libvulkan.so.1').write_text('not a library')
        out = subprocess.run([sys.executable, '-B', ROOT / 'scripts/gpu-info.py'], env={**os.environ, 'LD_LIBRARY_PATH': str(self.dir)},
                             capture_output=True, text=True, timeout=90)
        self.assertEqual(out.returncode, 0); self.assertRegex(out.stdout, r'^Vulkan: OSError: .*libvulkan'); self.assertIn('OpenCL', out.stdout)


if __name__ == '__main__': unittest.main()
