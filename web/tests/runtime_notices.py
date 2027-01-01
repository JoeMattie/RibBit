"""Compare the published Note Grid notices with the pinned Emscripten distribution."""

import sys
from pathlib import Path

site, emscripten = map(Path, sys.argv[1:])
notices = (site / 'grid/THIRD-PARTY-NOTICES.txt').read_bytes()
missing = []
for name in ('LICENSE', 'system/lib/libc/musl/COPYRIGHT'):
    original = (emscripten / name).read_bytes()
    if not original or original not in notices:
        missing.append(name)
if missing:
    sys.exit('Missing complete Emscripten notices: ' + ', '.join(missing))
