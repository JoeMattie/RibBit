"""Check the source before building and the exact directory uploaded to Pages."""

import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

FIRST_BETA = '6c55bd660826c877b7fac167b97ee9ff7e856f9c'
FILES = {'index.html', 'styles.css', 'ui.js', 'projects.js', 'engine.js',
         'engine.wasm', 'worklet.js', 'renderer.js'}


def check_revision(revision, tag, publish):
    if not re.fullmatch('[0-9a-f]{40}', revision):
        raise ValueError('Supply all 40 lowercase hex digits of the commit.')
    if publish != 'false' and not tag and revision != FIRST_BETA:
        raise ValueError('After the first browser beta, publication requires a verified test tag.')


def github(path):
    return json.loads(subprocess.check_output(['gh', 'api', f'repos/{{owner}}/{{repo}}/{path}']))


def check_release(tag, revision, get):
    number = r'(?:0|[1-9][0-9]*)'
    if not re.fullmatch(rf'{number}\.{number}\.{number}-test\.[1-9][0-9]*', tag):
        raise ValueError('Expected a test tag such as 0.1.0-test.2')
    target = get(f'git/ref/tags/{tag}')['object']
    release = get(f'releases/tags/{tag}')
    if (target['type'] != 'commit' or target['sha'] != revision or release['tag_name'] != tag
            or release['target_commitish'] != revision or release['draft'] is not False
            or release['prerelease'] is not True or not release['published_at']):
        raise ValueError('The tag and published test release must both name this commit.')

    footer = rf'^Version {re.escape(tag)}, commit {revision}\n<!-- run ([0-9]+) -->\s*\Z'
    evidence = re.search(footer, (release['body'] or '').replace('\r\n', '\n'), re.MULTILINE)
    if not evidence:
        raise ValueError('Missing release run or mismatched commit in the release notes.')
    run = get(f'actions/runs/{evidence[1]}')
    if (run['path'] != '.github/workflows/release.yml' or run['event'] != 'workflow_dispatch'
            or run['head_branch'] != 'main' or run['head_sha'] != revision
            or run['display_title'] != f'Test release {tag}'
            or run['status'] != 'completed' or run['conclusion'] != 'success'):
        raise ValueError('Expected a successful release run on main for this version.')
    return evidence[1]


GRID_FILES = {'index.html', 'main.js', 'canvas.js', 'fonts.js', 'input.js', 'instantiate.mjs',
              'meter.js', 'scheduling.js', 'grid.wasm', 'LICENSE.txt', 'NOTICE.txt', 'THIRD-PARTY-NOTICES.txt'}


def check_site(root, grid=False, report=False):
    expected = FILES | ({'grid'} if grid else set())
    if root.is_symlink() or {path.name for path in root.iterdir()} != expected:
        raise ValueError('Unexpected Pages root contents.')
    assets = {name: FILES for name in FILES}
    if grid:
        folder = root / 'grid'
        if folder.is_symlink() or not folder.is_dir() or {path.name for path in folder.iterdir()} != GRID_FILES:
            raise ValueError('Unexpected Note Grid package contents.')
        assets.update({'grid/' + name: GRID_FILES for name in GRID_FILES})
    manifest = hashlib.sha256()
    for name, siblings in sorted(assets.items()):
        path = root / name
        if path.is_symlink() or not path.is_file() or not path.stat().st_size:
            raise ValueError(f'Expected a nonempty regular file for {name}')
        data = path.read_bytes()
        if path.suffix in {'.html', '.js', '.mjs'}:
            allowed = {'data:,'} | {f'./{file}' for file in siblings}
            if grid and name == 'index.html':
                allowed.add('./grid/')
                if b'href="./grid/"' not in data:
                    raise ValueError('Missing Note Grid preview link.')
            references = r"""(?:src=|href=|from |new URL\(|fetch\(|addModule\()\s*["']([^"']+)"""
            for asset in re.findall(references, data.decode()):
                if asset not in allowed:
                    raise ValueError(f'{name} references {asset} outside the package')
        line = f'{hashlib.sha256(data).hexdigest()}  {name}'
        if report:
            print(line)
        manifest.update((line + '\n').encode())
    return manifest.hexdigest()


if __name__ == '__main__':
    if sys.argv[1] == 'source':
        revision, tag, publish = sys.argv[2:]
        check_revision(revision, tag, publish)
        if subprocess.check_output(['git', 'cat-file', '-t', revision]).strip() != b'commit':
            sys.exit('Expected a commit.')
        subprocess.run(['git', 'merge-base', '--is-ancestor', revision, 'HEAD'], check=True)
        if tag:
            run_id = check_release(tag, revision, github)
            print(f'Confirmed {tag} from release run {run_id}.')
    elif sys.argv[1] in ('site', 'grid-site'):
        print('SHA-256 of the sorted site manifest:', check_site(Path(sys.argv[2]), sys.argv[1] == 'grid-site', report=True))
    else:
        sys.exit('Expected source or site.')
