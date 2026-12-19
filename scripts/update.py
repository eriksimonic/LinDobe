#!/usr/bin/env python3
"""lindobe update: install LinDobe's newest release, the way LinDobe was installed (#171).
  lindobe update            show what is new and ask, then close the Adobe apps, download, check and install
  lindobe update --yes      the same without asking (the LinDobe window asks first)
  lindobe update --check    print what is known about the newest release as JSON (asks GitHub at most once a day;
                            --force asks now)
How each kind of install is updated:
  Flatpak       the release's CCINSTALLER.flatpak, installed with "flatpak install --bundle" on the host
  Arch package  the release's lindobe-*.pkg.tar.zst, installed with pacman (asks for your password)
  tarball       the release's lindobe-*-x86_64.tar.zst, unpacked to a new /opt/lindobe that then replaces the old
                one (asks for your password)
  git checkout  not updated here: git pull && scripts/build-wine.sh (docs/INSTALL.md)
Every download is checked against the SHA-256 GitHub lists for it before anything is installed. Nothing is sent
but the request for the release list and the download. LINDOBE_UPDATE_CHECK=0 turns the daily check off.
LINDOBE_UPDATE_URL replaces the release list's address (for tests: a file:// URL)."""
import hashlib, json, os, re, shutil, subprocess, sys, time

SRC = os.environ.get('LINDOBE_SRC') or os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
HOME = os.environ.get('LINDOBE_HOME') or os.path.join(
    os.environ.get('XDG_DATA_HOME') or os.path.expanduser('~/.local/share'), 'lindobe')
VERSION = open(os.path.join(SRC, 'VERSION')).read().strip()
REPO = os.environ.get('LINDOBE_REPO', 'le-birnes/LinDobe')
URL = os.environ.get('LINDOBE_UPDATE_URL', f'https://api.github.com/repos/{REPO}/releases/latest')
CACHE = os.path.join(HOME, 'update-check.json')
FLATPAK_ID = os.environ.get('FLATPAK_ID', 'io.github.le_birnes.LinDobe')


def version_key(v):
    return tuple(int(x) for x in re.findall(r'\d+', v)[:4])


def say(*a):
    print(*a, flush=True)


def fetch_release(force=False):
    """The newest release as {version, page, notes, assets: [{name, url, size, sha256}]}, or None when unknown."""
    if not force:
        try:
            with open(CACHE) as fh: c = json.load(fh)
            if time.time() - c['time'] < 86400 and c.get('url') == URL: return c['release']
        except (OSError, ValueError, KeyError, TypeError):
            pass
    r = subprocess.run(['curl', '-fsSL', '--max-time', '20', '-H', 'Accept: application/vnd.github+json', URL],
                       capture_output=True, text=True)
    try:
        j = json.loads(r.stdout)
        rel = {'version': j['tag_name'].lstrip('v'), 'page': j['html_url'], 'notes': j.get('body') or '',
               'assets': [{'name': a['name'], 'url': a['browser_download_url'], 'size': a['size'],
                           'sha256': (a.get('digest') or '').removeprefix('sha256:')} for a in j.get('assets', [])]}
    except (ValueError, KeyError, TypeError, AttributeError):
        return None                                   # offline or rate-limited: ask again next time
    os.makedirs(HOME, exist_ok=True)
    with open(CACHE + '.new', 'w') as fh: json.dump({'time': time.time(), 'url': URL, 'release': rel}, fh)
    os.replace(CACHE + '.new', CACHE)
    return rel


def install_kind():
    """flatpak-user | flatpak-system | source | pacman:<package> | tarball | unknown"""
    if os.path.exists('/.flatpak-info'):
        app_path = ''
        for line in open('/.flatpak-info'):
            if line.startswith('app-path='): app_path = line.split('=', 1)[1].strip()
        user_dir = os.path.join(os.path.expanduser('~'), '.local/share/flatpak')
        return 'flatpak-user' if app_path.startswith(user_dir + '/') else 'flatpak-system'
    if os.path.isdir(os.path.join(SRC, '.git')): return 'source'
    if shutil.which('pacman'):
        r = subprocess.run(['pacman', '-Qqo', os.path.join(SRC, 'VERSION')], capture_output=True, text=True)
        if r.returncode == 0 and r.stdout.strip(): return 'pacman:' + r.stdout.split()[0]
    if os.path.realpath(SRC) == '/opt/lindobe': return 'tarball'
    return 'unknown'


def asset_for(rel, kind):
    pattern = {'flatpak': r'.*\.flatpak$', 'pacman': r'^lindobe-[\d.]+-\d+-x86_64\.pkg\.tar\.zst$',
               'tarball': r'^lindobe-[\d.]+-x86_64\.tar\.zst$'}.get(kind.split('-')[0].split(':')[0])
    if not pattern: return None
    return next((a for a in rel['assets'] if re.match(pattern, a['name']) and re.fullmatch(r'[0-9a-f]{64}', a['sha256'])),
                None)


def status(force=False):
    off = os.environ.get('LINDOBE_UPDATE_CHECK', '1') == '0'
    rel = None if off else fetch_release(force)
    kind = install_kind()
    out = {'current': VERSION, 'kind': kind, 'checked': not off and rel is not None}
    if rel:
        a = asset_for(rel, kind)
        out.update(latest=rel['version'], newer=version_key(rel['version']) > version_key(VERSION), page=rel['page'],
                   notes=rel['notes'], can_install=a is not None, size=a['size'] if a else 0,
                   needs_password=kind.startswith('pacman:') or kind == 'tarball')
    return out, rel


def as_root(cmd):
    if os.geteuid() == 0: return cmd
    if (os.environ.get('DISPLAY') or os.environ.get('WAYLAND_DISPLAY')) and shutil.which('pkexec'):
        return ['pkexec'] + cmd                       # the desktop's own password window
    if shutil.which('sudo') and sys.stdin.isatty(): return ['sudo'] + cmd
    sys.exit('LinDobe is installed for the whole system and updating it needs administrator rights, '
             'but neither pkexec nor a terminal for sudo is available.')


def download(a, dest):
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    say(f'Downloading {a["name"]} ({a["size"] / 1e6:.0f} MB)')
    p = subprocess.Popen(['curl', '-fsSL', '--retry', '3', '-o', dest + '.part', a['url']])
    last = -1
    while p.poll() is None:
        time.sleep(0.5)
        try: pct = int(100 * os.path.getsize(dest + '.part') / max(a['size'], 1))
        except OSError: pct = 0
        if pct != last: say(f'progress {min(pct, 100)}'); last = pct
    if p.returncode != 0:
        sys.exit(f'The download failed (curl exit {p.returncode}). Check the internet connection and try again.')
    h = hashlib.sha256()
    with open(dest + '.part', 'rb') as fh:
        for block in iter(lambda: fh.read(1 << 20), b''): h.update(block)
    if h.hexdigest() != a['sha256']:
        os.remove(dest + '.part')
        sys.exit('The download does not match the checksum GitHub lists for it; nothing was installed. Try again later.')
    os.replace(dest + '.part', dest)
    say('progress 100'); say('Download checked (SHA-256)')


def install(rel, kind):
    a = asset_for(rel, kind)
    if not a:
        sys.exit(f'This LinDobe ({kind}) cannot update itself. Get {rel["version"]} at {rel["page"]}'
                 + (' or run: git pull && scripts/build-wine.sh' if kind == 'source' else ''))
    say('Closing the Adobe apps')
    if subprocess.run([os.path.join(SRC, 'bin', 'lindobe'), 'off']).returncode != 0:
        sys.exit('An Adobe app is still open (maybe asking to save). Close it, then update again.')
    dest = os.path.join(HOME, 'cache', 'update', a['name'])
    download(a, dest)
    say(f'Installing LinDobe {rel["version"]}')
    if kind.startswith('flatpak'):
        # A bundle has no update source of its own: install the new one over it, on the host (Flatpak's
        # org.freedesktop.Flatpak permission). The running LinDobe keeps its files until it is closed.
        r = subprocess.run(['flatpak-spawn', '--host', 'flatpak', 'install', '--' + kind.split('-')[1],
                            '--noninteractive', '-y', '--bundle', dest])
    elif kind.startswith('pacman:'):
        # --ask 4: answer yes to "remove the conflicting package?" (lindobe-bin -> lindobe, same files)
        r = subprocess.run(as_root(['pacman', '-U', '--noconfirm', '--ask', '4', dest]))
    else:  # tarball: unpack beside, then swap, so no file of the old version stays behind
        r = subprocess.run(as_root(['sh', '-ec', '''
            new=/opt/.lindobe-update; trap 'rm -rf "$new"' EXIT; rm -rf "$new" /opt/lindobe.old; mkdir -p "$new"
            tar -C "$new" --no-same-owner -xf "$1"
            [ -x "$new/opt/lindobe/bin/lindobe" ]
            mv /opt/lindobe /opt/lindobe.old && mv "$new/opt/lindobe" /opt/lindobe
            rm -rf /opt/lindobe.old "$new"''', 'lindobe-update', dest]))
    if r.returncode != 0:
        sys.exit(f'Installing failed (exit {r.returncode}); LinDobe {VERSION} is still installed.')
    os.remove(dest)
    say(f'LinDobe {rel["version"]} is installed. Open LinDobe again to use it.')


def main(args):
    if '-h' in args or '--help' in args:
        say(__doc__.split('\nHow')[0]); return 0
    st, rel = status(force='--force' in args or '--check' not in args)
    if '--check' in args:
        print(json.dumps(st)); return 0
    if os.environ.get('LINDOBE_UPDATE_CHECK', '1') == '0':
        say('The update check is off (LINDOBE_UPDATE_CHECK=0).'); return 0
    if not rel:
        sys.exit('Could not reach GitHub to look for a new release. Check the internet connection.')
    if not st['newer']:
        say(f'LinDobe {VERSION} is the newest version.'); return 0
    say(f'LinDobe {st["latest"]} is out (you have {VERSION}): {st["page"]}')
    if '--yes' not in args:
        if not st['can_install']:
            return install(rel, st['kind'])           # explains how to update this kind of install
        notes = rel['notes'].strip().splitlines()
        say('\n' + '\n'.join(notes[:40]) + ('\n…' if len(notes) > 40 else '') + '\n')
        try:
            ok = input(f'Install it now ({st["size"] / 1e6:.0f} MB)? Open Adobe apps are closed first. [y/N] ')
        except EOFError:
            ok = ''
        if ok.strip().lower() not in ('y', 'yes'): return 0
    install(rel, st['kind'])
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
