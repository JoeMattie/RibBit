"""Emit the resource symbols used by the desktop painters without a native JUCE build."""
import re
import sys
from pathlib import Path

out, site = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
app = Path('app')
groups = {
    'LicenceData': [site / name for name in ('LICENSE.txt', 'NOTICE.txt', 'THIRD-PARTY-NOTICES.txt')],
    'LogoData': [app / 'logo' / name for name in
                 ('ribbit-frog.svg', 'ribbit-logo-slots-on-dark.svg', 'ribbit-logo-slots-on-light.svg')],
    'GlassData': sorted((app / 'patterns/glass').glob('*.png')),
    'PedalData': sorted(p for p in (app / 'mixer/pedals').iterdir() if p.suffix in ('.jpg', '.png', '.svg')),
}

with (out / 'assets.cpp').open('w') as source:
    print('#include <cstring>', file=source)
    for group, files in groups.items():
        print(f'#include "{group}.h"\nnamespace {group} {{', file=source)
        names = []
        with (out / f'{group}.h').open('w') as header:
            print(f'#pragma once\nnamespace {group} {{', file=header)
            for path in files:
                name = re.sub('[^a-zA-Z0-9_]', '', path.name.replace('.', '_'))
                names.append(name)
                print(f'extern const char* {name};\nconstexpr int {name}Size = {path.stat().st_size};', file=header)
                print(f'static const unsigned char {name}Bytes[] = {{\n'
                      f'#embed "{path.resolve()}" suffix(,)\n0}};\n'
                      f'const char* {name} = reinterpret_cast<const char*>({name}Bytes);', file=source)
            if group == 'PedalData':
                print('const char* getNamedResource(const char*, int&);', file=header)
                print('const char* getNamedResource(const char* name, int& size) {', file=source)
                for name in names:
                    print(f'    if (std::strcmp(name, "{name}") == 0) {{ size = {name}Size; return {name}; }}', file=source)
                print('    size = 0;\n    return nullptr;\n}', file=source)
            print('}', file=header)
        print('}', file=source)
