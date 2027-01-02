"""Check the source before building and the exact directory uploaded to Pages."""

import hashlib
import json
import re
import subprocess
import sys
from html.parser import HTMLParser
from pathlib import Path

FILES = {'index.html', 'styles.css', 'ui.js', 'projects.js', 'engine.js',
         'engine.wasm', 'worklet.js', 'renderer.js'}
GRID_FILES = {'index.html', 'main.js', 'canvas.js', 'fonts.js', 'input.js', 'instantiate.mjs',
              'meter.js', 'scheduling.js', 'grid.wasm', 'LICENSE.txt', 'NOTICE.txt', 'THIRD-PARTY-NOTICES.txt'}
DESKTOP_FILES = GRID_FILES - {'meter.js'} | {
    'audio.js', 'audio-worklet.js', 'export-worker.js', 'export.js', 'exportMidi.js',
    'midi.js', 'recovery.js', 'settings.js', 'song.js',
}
ICONS = [{'src': f'./ribbit-{size}.png', 'sizes': f'{size}x{size}', 'type': 'image/png'}
         for size in (192, 512)]
HOME_FILES = {'manifest.webmanifest'} | {icon['src'][2:] for icon in ICONS}
LAYOUTS = {
    'site': {'': FILES},
    'grid-site': {'': FILES, 'grid': GRID_FILES},
    'desktop-site': {'': DESKTOP_FILES | HOME_FILES, 'classic': FILES | HOME_FILES},
}
LINKS = {
    'grid-site': {'index.html': './grid/'},
    'desktop-site': {'index.html': './classic/', 'classic/index.html': '../'},
}


def check_revision(revision, expected, publish):
    if not re.fullmatch('[0-9a-f]{40}', revision):
        raise ValueError('Supply all 40 lowercase hex digits of the commit.')
    if (publish != 'false' or expected) and not re.fullmatch('[0-9a-f]{64}', expected):
        raise ValueError('Supply the SHA-256 of the verified site manifest.')


class PageTargets(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = set()

    def handle_starttag(self, tag, attrs):
        self.ids.update(value for key, value in attrs if key == 'id' and value)


def references(path, name, data, link):
    if path.suffix == '.webmanifest':
        manifest = json.loads(data)
        labels = {'name', 'short_name', 'background_color', 'theme_color'}
        if (not isinstance(manifest, dict)
                or manifest.keys() != labels | {'start_url', 'scope', 'display', 'icons'}
                or not all(isinstance(manifest[key], str) and manifest[key] for key in labels)
                or manifest['start_url'] != './' or manifest['scope'] != './'
                or manifest['display'] != 'standalone' or manifest['icons'] != ICONS):
            raise ValueError(f'Invalid Home Screen manifest in {name}')
        return {icon['src'] for icon in manifest['icons']}
    if path.suffix not in {'.html', '.js', '.mjs', '.css'}:
        return set()
    source = data.decode()
    if path.suffix == '.html':
        targets = PageTargets()
        targets.feed(source)
        anchor = r"""(<a(?=\s)[^<>]*?\s)href\s*=\s*(["'])#([^"'\s]+)\2"""
        source = re.sub(anchor, lambda m: m[1] if m[3] in targets.ids else m[0], source)
    if link:
        source, count = re.subn(rf'<a\b[^>]*\shref="{re.escape(link)}"', '', source)
        if not count:
            raise ValueError(f'{name} must link to {link}')
    if name == 'classic/index.html' and not re.search(r'<input\b[^>]*type="file"[^>]*accept="[.]ribweb"', source):
        raise ValueError('Missing .ribweb file picker.')
    pattern = (r"""(?:\b(?:src|href)\s*=|\b(?:from|import)\s+|"""
               r"""\b(?:new URL|new Worker|fetch|addModule|import)\s*\()\s*["'`]([^"'`]+)["'`]""")
    refs = set(re.findall(pattern, source))
    refs.update(re.findall(r"""\burl\(\s*["']?([^"')\s]+)""", source, re.I))
    return refs - {'data:,'}


def check_site(root, mode='site', expected='', report=False):
    layout = LAYOUTS[mode]
    assets = {}
    for folder, files in layout.items():
        directory = root / folder
        entries = files if folder else files | (layout.keys() - {''})
        if (directory.is_symlink() or not directory.is_dir()
                or {path.name for path in directory.iterdir()} != entries):
            raise ValueError(f'Unexpected Pages contents in {directory}')
        for file in files:
            assets[(Path(folder) / file).as_posix()] = files

    manifest = hashlib.sha256()
    dependencies = {}
    for name, siblings in sorted(assets.items()):
        path = root / name
        if path.is_symlink() or not path.is_file() or not path.stat().st_size:
            raise ValueError(f'Expected a nonempty regular file for {name}')
        data = path.read_bytes()
        if path.suffix == '.wasm' and not data.startswith(b'\0asm\1\0\0\0'):
            raise ValueError(f'Invalid WebAssembly header in {name}')
        if path.suffix == '.png' and not data.startswith(b'\x89PNG\r\n\x1a\n'):
            raise ValueError(f'Invalid PNG header in {name}')
        refs = references(path, name, data, LINKS.get(mode, {}).get(name))
        outside = refs - {f'./{file}' for file in siblings}
        if outside:
            raise ValueError(f'{name} references {sorted(outside)} outside the package')
        dependencies[name] = {Path(name).with_name(ref[2:]).as_posix() for ref in refs}
        line = f'{hashlib.sha256(data).hexdigest()}  {name}'
        if report:
            print(line)
        manifest.update((line + '\n').encode())

    if mode == 'desktop-site':
        pending = ['index.html', 'classic/index.html']
        while pending:
            name = pending.pop()
            pending.extend(dependencies.pop(name, ()))
        if dependencies:
            raise ValueError(f'Unreferenced Pages files: {sorted(dependencies)}')
    digest = manifest.hexdigest()
    if expected and digest != expected:
        raise ValueError(f'Expected site manifest {expected}, got {digest}')
    return digest


if __name__ == '__main__':
    if sys.argv[1] == 'source':
        revision, expected, publish = sys.argv[2:]
        check_revision(revision, expected, publish)
        if subprocess.check_output(['git', 'cat-file', '-t', revision]).strip() != b'commit':
            sys.exit('Expected a commit.')
        subprocess.run(['git', 'merge-base', '--is-ancestor', revision, 'HEAD'], check=True)
    elif sys.argv[1] in LAYOUTS:
        mode, directory, expected = sys.argv[1:]
        print('SHA-256 of the sorted site manifest:', check_site(Path(directory), mode, expected, report=True))
    else:
        sys.exit('Expected source or site.')
