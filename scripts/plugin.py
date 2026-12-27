#!/usr/bin/env python3
"""lindobe plugin: install the plug-in packages of the Adobe apps (.ccx and .zxp), list them, remove them.
  lindobe plugin FILE...          say what is in the package, ask, install it. A double-click on a package does this too
  lindobe plugin --yes FILE...    the same without asking
  lindobe plugin list             the plug-ins that Adobe's installer knows
  lindobe plugin remove "NAME"    remove one of them
The work is done by Adobe's own installer (UnifiedPluginInstallerAgent), which every Creative Cloud brings along. It asks
nothing, so LinDobe does: in the terminal, or in a window (lib/ask.exe, tools/ask) when there is none. docs/PLUGINS.md"""
import json, os, re, shutil, subprocess, sys, tempfile, zipfile
import xml.etree.ElementTree as ET

SRC = os.environ.get('LINDOBE_SRC') or os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
HOME = os.environ.get('LINDOBE_HOME') or os.path.join(
    os.environ.get('XDG_DATA_HOME') or os.path.expanduser('~/.local/share'), 'lindobe')
PREFIX = os.environ.get('WINEPREFIX') or os.path.join(HOME, 'prefix')
INSTALLER = os.path.join(PREFIX, 'drive_c/Program Files/Common Files/Adobe/Adobe Desktop Common/RemoteComponents/UPI',
                         'UnifiedPluginInstallerAgent/UnifiedPluginInstallerAgent.exe')
LOG = os.path.join(HOME, 'logs', 'plugin.log')
TRUST = ('Plug-ins are programs: they can read and change your files. Install only what comes from a place you trust.')

# The apps' codes in the packages, in capitals: host.app in a .ccx, the host list in a .zxp
APPS = {'PS': 'Photoshop', 'PHXS': 'Photoshop', 'PHSP': 'Photoshop', 'ID': 'InDesign', 'IDSN': 'InDesign',
        'AI': 'Illustrator', 'ILST': 'Illustrator', 'PREMIEREPRO': 'Premiere Pro', 'PPRO': 'Premiere Pro',
        'AEFT': 'After Effects', 'AEFX': 'After Effects', 'AFTEREFFECTS': 'After Effects', 'AUDT': 'Audition',
        'FLPR': 'Animate', 'IC': 'InCopy', 'AICY': 'InCopy', 'KBRG': 'Bridge', 'AME': 'Media Encoder',
        'DRWV': 'Dreamweaver', 'PRLD': 'Prelude', 'MUSE': 'Muse', 'XD': 'XD'}

# What Adobe's installer means by its numbers: its page "Plugin installation errors using ExManCmd or UPIA" and its log
NO_APP = 'None of your Adobe apps can use it.'
STATUS = {192: 'Your Creative Cloud is too old for it. Open it (lindobe cc), let it update itself, then open the package again.',
          402: 'It is not signed, or its signature is broken. Get it again from its maker.',
          403: NO_APP, 411: NO_APP, 458: NO_APP, 459: NO_APP, 433: NO_APP,
          406: 'Adobe\'s installer has no plug-in with this name. "lindobe plugin list" shows the names. A plug-in that '
               'Creative Cloud installed is removed there: Stock & Marketplace > Plugins.',
          407: 'It needs another plug-in, which has to be installed first.',
          408: 'It needs another plug-in, which has to be installed first.',
          412: 'Another plug-in of the same name is installed. Remove that one first.',
          418: 'A newer version of it is installed.',
          429: 'This version of it is installed already.', 506: 'This version of it is installed already.',
          456: 'Close the Adobe app it belongs to, then open the package again.',
          631: 'You are signed out. Open Creative Cloud (lindobe cc), sign in, then open the package again.'}


class Problem(Exception):
    """Something the user can read and act on."""


def clean(text, length=80):
    """A text out of a package, fit for one line of a question."""
    text = ' '.join(''.join(c if c.isprintable() else ' ' for c in str(text)).split())
    return text if len(text) <= length else text[:length - 1] + '…'


def join(words):
    return words[0] if len(words) == 1 else ', '.join(words[:-1]) + ' and ' + words[-1] if words else ''


def for_apps(hosts):
    """{name: oldest version} from the pairs of a code and a version, which can be a range: [13.0,99.9]"""
    apps = {}
    for code, version in hosts:
        oldest = re.search(r'\d+(\.\d+)?', str(version or ''))
        if code: apps.setdefault(APPS.get(str(code).upper(), clean(code, 30)), oldest[0] if oldest else '')
    return apps


def read_package(path):
    """What the package says about itself: {kind, name, version, apps: {name: oldest version}}.
    kind: ccx (UXP), zxp (CEP), mxi (older ones)"""
    if not os.path.isfile(path):
        raise Problem('This file does not exist.' if not os.path.exists('/.flatpak-info') else
                      'This file does not exist, or lies in a folder that LinDobe\'s Flatpak cannot see. Put it into your home folder.')
    if not path.lower().endswith(('.ccx', '.zxp')):
        raise Problem('Plug-in packages of the Adobe apps end in .ccx or .zxp. A plug-in that comes with a setup program is '
                      'installed with: lindobe run setup.exe')
    try:
        with zipfile.ZipFile(path) as z:
            names = {n.lower(): n for n in z.namelist()}

            def read(name):
                with z.open(names[name]) as f: data = f.read(2**20 + 1)
                if len(data) > 2**20: raise ValueError('too large')
                return data
            if 'manifest.json' in names:
                m = json.loads(read('manifest.json').decode('utf-8-sig'))
                hosts = m.get('host') or []
                name = m.get('name') or m.get('id')
                if isinstance(name, dict): name = name.get('default') or next(iter(name.values()), '')
                return {'kind': 'ccx', 'name': clean(name), 'version': clean(m.get('version') or '', 20),
                        'apps': for_apps((h.get('app'), h.get('minVersion'))
                                         for h in (hosts if isinstance(hosts, list) else [hosts]))}
            if 'csxs/manifest.xml' in names:
                m = ET.fromstring(read('csxs/manifest.xml'))
                name = m.get('ExtensionBundleName') or m.findtext('.//UI/Menu') or m.get('ExtensionBundleId')
                return {'kind': 'zxp', 'name': clean(name), 'version': clean(m.get('ExtensionBundleVersion') or '', 20),
                        'apps': for_apps((h.get('Name'), h.get('Version')) for h in m.iter('Host'))}
            mxi = next((n for n in names if n.endswith('.mxi') and '/' not in n), None)
            if mxi:
                m = ET.fromstring(read(mxi))
                return {'kind': 'mxi', 'name': clean(m.get('name')), 'version': clean(m.get('version') or '', 20),
                        'apps': for_apps((p.get('familyname') or p.get('name'), p.get('version')) for p in m.iter('product'))}
    except (OSError, ValueError, KeyError, TypeError, AttributeError, RuntimeError, NotImplementedError,
            zipfile.BadZipFile, ET.ParseError):
        raise Problem('The package cannot be read: it is damaged, or its download is incomplete.') from None
    raise Problem('This is not a plug-in package of the Adobe apps: it says nothing about a plug-in.')


def wine(program, *args, folder=None):
    """Run a Windows program to its end; what it printed. Through a file, not a pipe: a helper that Adobe's installer leaves
    running would keep a pipe open."""
    os.makedirs(os.path.dirname(LOG), exist_ok=True)
    with tempfile.TemporaryFile() as out, open(LOG, 'ab') as log:
        try: subprocess.run(['wine', program, *args], cwd=folder, stdin=subprocess.DEVNULL, stdout=out, stderr=log, timeout=900)
        except subprocess.TimeoutExpired: raise Problem('Adobe\'s installer did not finish within 15 minutes.') from None
        except OSError as e: raise Problem(f'LinDobe\'s Wine could not start: {e.strerror}.') from None
        out.seek(0)
        text = out.read().decode('utf-8', 'replace').replace('\r', '')
        log.write(text.encode())
    return text


def installer(*args):
    """Run Adobe's installer. It always ends with 0 and may print "successful" before a failure, so only its text and its
    status numbers count."""
    if not os.path.isfile(INSTALLER):
        raise Problem('Adobe\'s installer for plug-ins is missing here. It comes with Creative Cloud: open it once '
                      '(lindobe cc) and let it update itself.')
    text = wine(os.path.basename(INSTALLER), *args, folder=os.path.dirname(INSTALLER))   # elsewhere it fails: -198
    failed = re.search(r'Failed to [^\n]*status = (-?\d+)', text)
    if failed:
        number = abs(int(failed[1]))
        reason = STATUS.get(number) or (
            'The package is damaged, or its maker put it together wrong. Download it again.' if 151 <= number <= 191 or 251 <= number <= 278 else
            'Its licence could not be checked. Open Creative Cloud (lindobe cc), sign in, then open the package again.'
            if 601 <= number <= 604 or 651 <= number <= 653 else 'Adobe\'s installer gave no reason that LinDobe knows.')
        raise Problem(f'{reason}\n\nAdobe\'s installer says: status -{number}')
    return text


def install(path, package):
    """Hand the package to Adobe's installer, under a plain name on drive C:, whatever the path to it looks like."""
    temp = os.path.join(PREFIX, 'drive_c/windows/temp')
    os.makedirs(temp, exist_ok=True)
    folder = tempfile.mkdtemp(prefix='lindobe-', dir=temp)
    try:
        name = 'plugin' + os.path.splitext(path)[1].lower()
        shutil.copyfile(path, os.path.join(folder, name))
        try: text = installer('/install', f'C:\\windows\\temp\\{os.path.basename(folder)}\\{name}')
        except Problem as problem:
            made_for = join([f'{app} {oldest} or newer' if oldest else app for app, oldest in package['apps'].items()])
            raise Problem(str(problem).replace(NO_APP, f'{NO_APP} It is made for {made_for}.') if made_for else str(problem)) from None
        if 'Installation Successful' not in text:
            raise Problem(f'Adobe\'s installer did not say that it worked. What it said is in {LOG}')
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def question(path, package):
    apps = join(list(package['apps']))
    about = ', '.join(filter(None, ['Version ' + package['version'] if package['version'] else '', 'for ' + apps if apps else '']))
    return '\n\n'.join(filter(None, [about and about[0].upper() + about[1:] + '.', TRUST, 'File: ' + clean(os.path.basename(path), 120)]))


def where(package):
    """Where the user finds the new plug-in."""
    apps = join(list(package['apps'])) or 'the app'
    text = f'If {apps} is open, close it and start it again.' if len(package['apps']) < 2 else \
        'Close the app you want it in and start it again.'
    menu = {'ccx': 'Look for it in the app\'s menu Plugins.', 'zxp': 'Look for it in the app\'s menu Window > Extensions.'}
    return ' '.join(filter(None, [text, menu.get(package['kind'])]))


class Terminal:
    def ask(self, heading, text):
        print(f'{heading}\n{text}')
        try: answer = input('Install it? [y/N] ')
        except (EOFError, KeyboardInterrupt): print(); answer = ''
        return answer.strip().lower() in ('y', 'yes')

    def work(self, heading, text): print(heading, flush=True)
    def done(self, heading, text): print(f'{heading}. {text}')
    def failed(self, heading, text): print(f'{heading}. {text}', file=sys.stderr)
    def close(self): pass


class Quiet(Terminal):
    """--yes"""
    def ask(self, heading, text): return True


class Window:
    """lib/ask.exe: a question, a bar while it works and the result, in a window that looks like the apps' own."""
    def __init__(self, program):
        self.process = None
        self.program = program

    def say(self, kind, *fields):
        if not self.process:
            os.makedirs(os.path.dirname(LOG), exist_ok=True)
            with open(LOG, 'ab') as log:
                self.process = subprocess.Popen(['wine', self.program], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log)
        line = '\t'.join([kind, *(f.replace('\\', '\\\\').replace('\n', '\\n').replace('\t', ' ') for f in fields)])
        try:
            self.process.stdin.write((line + '\n').encode())
            self.process.stdin.flush()
        except OSError:
            pass   # closed: the result is in the notice below

    def ask(self, heading, text):
        self.say('ask', heading, text, 'Install')
        answer = self.process.stdout.readline().strip()
        if answer in (b'yes', b'no'): return answer == b'yes'
        notify(heading, 'LinDobe could not open its window to ask. In a terminal: lindobe plugin FILE')
        raise SystemExit(1)

    def work(self, heading, text): self.say('work', heading, text)

    def done(self, heading, text, kind='done'):
        self.say(kind, heading, text)
        if self.process.poll() is not None: notify(heading, text)

    def failed(self, heading, text): self.done(heading, text, 'failed')

    def close(self):
        if self.process:
            self.process.stdin.close()
            self.process.wait()
            self.process = None


def notify(title, text):
    print(f'{title}. {text}', file=sys.stderr)
    subprocess.run(['bash', '-c', 'source "$1/bin/app-catalog.sh"; aw_notify "$2" "$3"', 'lindobe', SRC, 'LinDobe: ' + title, text])


def question_window():
    """The window's program: from the package, or built here for a git checkout with MinGW. None: no window."""
    packaged, program = os.path.join(SRC, 'lib/ask.exe'), os.path.join(HOME, 'ask.exe')
    if os.path.isfile(packaged): return packaged
    tools, resource = os.path.join(SRC, 'tools/ask'), os.path.join(HOME, 'ask-manifest.o')
    sources = [os.path.join(tools, name) for name in ('ask.c', 'ask.rc', 'ask.manifest')]
    try:
        if os.path.isfile(program) and all(os.path.getmtime(program) >= os.path.getmtime(source) for source in sources): return program
        subprocess.run(['x86_64-w64-mingw32-windres', '-I', tools, os.path.join(tools, 'ask.rc'), resource], check=True)
        subprocess.run(['x86_64-w64-mingw32-gcc', '-O2', '-mwindows', '-o', program, os.path.join(tools, 'ask.c'), resource,
                        '-lcomctl32'], check=True)
    except (OSError, subprocess.CalledProcessError):
        return None
    return program


def install_all(files, yes):
    if yes: screen = Quiet()
    elif sys.stdin.isatty() and sys.stdout.isatty(): screen = Terminal()
    else:
        program = question_window()
        if not program:
            notify('This needs a terminal', 'LinDobe asks before it installs a plug-in: lindobe plugin FILE')
            return 1
        screen = Window(program)
    failures = 0
    for path in files:
        name = clean(os.path.basename(path))
        try:
            package = read_package(path)
            name = package['name'] or name
            if screen.ask(f'Install the plug-in “{name}”?', question(path, package)):
                screen.work(f'Installing “{name}”…', 'This takes a few seconds.')
                install(path, package)
                screen.done(f'“{name}” is installed', where(package))
        except Problem as problem:
            failures += 1
            screen.failed(f'“{name}” could not be installed', str(problem))
        screen.close()
    return 1 if failures else 0


def show_list():
    """Adobe's list has a table for every app, empty ones too; print the apps that have something."""
    app, found = '', 0
    for line in installer('/list', 'all').split('\n'):
        head = re.match(r'\s*\d+ extensions? installed for (.+?)(?: \(ver ([\d.]+)\))?\s*$', line)
        row = re.match(r'\s*(\w+)\s{2,}(.+?)\s{2,}(\S+)\s*$', line)
        if head: app = re.sub(r' 64$', '', head[1]) + ('' if re.search(r' 20\d\d', head[1]) or not head[2] else ' ' + head[2])
        elif row and row[1] != 'Status':
            found += 1
            print(f'{row[2]} {row[3]}, for {app}' + ('' if row[1] == 'Enabled' else f' ({row[1].lower()})'))
    if not found: print('No plug-ins are installed.')
    return 0


def main(args):
    if not args or args[0] in ('-h', '--help', 'help'):
        print(__doc__)
        return 0 if args else 2
    try:
        if args == ['list']: return show_list()
        if args[0] == 'remove':
            if len(args) != 2: raise Problem('usage: lindobe plugin remove "NAME"')
            if 'Removal Successful' not in installer('/remove', args[1]):
                raise Problem(f'Adobe\'s installer did not say that it worked. What it said is in {LOG}')
            print(f'“{args[1]}” is removed.')
            return 0
    except Problem as problem:
        print(problem, file=sys.stderr)
        return 1
    yes = '--yes' in args
    files = [a for a in args if a != '--yes']
    unknown = next((a for a in files if a.startswith('-')), None)
    if unknown or not files:
        print(f'unknown option: {unknown}' if unknown else 'which package? lindobe plugin FILE', file=sys.stderr)
        return 2
    return install_all(files, yes)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
