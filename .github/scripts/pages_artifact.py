"""Restore the exact site from a successful Browser Pages verification."""

import hashlib
import io
import json
import re
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path


def check_origin(run, revision):
    title = f'Browser Pages for {revision} (publish requested = false)'
    if (run['path'] != '.github/workflows/pages.yml' or run['event'] != 'workflow_dispatch'
            or run['head_branch'] != 'main' or run['display_title'] != title
            or run['status'] != 'completed' or run['conclusion'] != 'success'):
        raise ValueError('Expected a successful Browser Pages verification on main for this revision.')


def unpack(stream, root):
    with tarfile.open(fileobj=stream, mode='r:') as archive:
        for member in archive:
            path = Path(member.name)
            if (path.is_absolute() or '..' in path.parts
                    or not (member.isdir() or member.isfile())):
                raise ValueError(f'Unexpected Pages archive entry: {member.name}')
            if member.isfile():
                target = root / path
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open('xb') as out:
                    out.write(archive.extractfile(member).read())


def github(path):
    return subprocess.check_output(['gh', 'api', f'repos/JoeMattie/RibBit/actions/{path}'])


def restore(artifact_id, revision, root):
    if not re.fullmatch('[1-9][0-9]*', artifact_id):
        raise ValueError('Supply the artifact ID from the verification run.')
    path = f'artifacts/{artifact_id}'
    artifact = json.loads(github(path))
    if artifact['name'] != 'github-pages' or artifact['expired']:
        raise ValueError('Expected an unexpired github-pages artifact.')
    run_id = artifact['workflow_run']['id']
    run = json.loads(github(f'runs/{run_id}'))
    check_origin(run, revision)
    subprocess.run(['git', 'merge-base', '--is-ancestor', run['head_sha'], 'HEAD'], check=True)
    subprocess.run(['git', 'merge-base', '--is-ancestor', revision, run['head_sha']], check=True)
    data = github(f'{path}/zip')
    if artifact['digest'] != 'sha256:' + hashlib.sha256(data).hexdigest():
        raise ValueError('The downloaded ZIP does not match the GitHub artifact digest.')
    with zipfile.ZipFile(io.BytesIO(data)) as package:
        with package.open('artifact.tar') as stream:
            unpack(stream, root)
    print(f'Restored github-pages artifact {artifact_id} from verification run {run_id}.')


if __name__ == '__main__':
    restore(sys.argv[1], sys.argv[2], Path(sys.argv[3]))
