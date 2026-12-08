#!/usr/bin/env python3
"""Copies the MSVC headers/libraries and the Windows SDK from a Windows installation into $SSF2T_BUILD/deps/winsys and
writes the case-insensitive overlay that lets clang on Linux use them. These files are Microsoft's: never commit them.

  python3 -I tools/online-build/windows-sdk.py <VS>/VC "<...>/Windows Kits/10"
"""
import json
import os
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PINS = dict(line.split('=', 1) for line in (HERE / 'versions.env').read_text().split()
            if '=' in line and not line.startswith('#'))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    visual_c, kits = Path(sys.argv[1]), Path(sys.argv[2])
    toolset, sdk = PINS['MSVC_TOOLSET'], PINS['WINDOWS_SDK_VERSION']
    build = Path(os.environ.get('SSF2T_BUILD') or Path.home() / 'ssf2t-build').resolve()
    out = build / 'deps' / 'winsys'
    sources = [(visual_c / 'Tools/MSVC' / toolset / 'include', out / 'VC/include'),
               (visual_c / 'Tools/MSVC' / toolset / 'lib/x64', out / 'VC/lib/x64')]
    sources += [(kits / 'Include' / sdk / part, out / 'Kits/10/Include' / sdk / part)
                for part in ('ucrt', 'um', 'shared', 'winrt', 'cppwinrt')]
    sources += [(kits / 'Lib' / sdk / part / 'x64', out / 'Kits/10/Lib' / sdk / part / 'x64') for part in ('ucrt', 'um')]
    redist = sorted(visual_c.glob('Redist/MSVC/*/x64/*.CRT/*.dll'))
    missing = [str(source) for source, _ in sources if not source.is_dir()]
    if missing or not redist:
        sys.exit('ERROR: not found (versions are pinned in tools/online-build/versions.env):\n  '
                 + '\n  '.join(missing or [str(visual_c / 'Redist/MSVC')]))
    if out.exists():
        shutil.rmtree(out)
    for source, target in sources:
        shutil.copytree(source, target)
    (out / 'redist').mkdir()
    for dll in redist:
        shutil.copy2(dll, out / 'redist' / dll.name.lower())

    def node(path, name):
        entries = []
        for item in sorted(os.scandir(path), key=lambda e: e.name):
            if item.is_dir(follow_symlinks=False):
                entries.append(node(item.path, item.name))
                continue
            entries.append({'type': 'file', 'name': item.name, 'external-contents': item.path})
            lower = os.path.join(path, item.name.lower())
            if item.name.lower().endswith('.lib') and item.name != item.name.lower() and not os.path.exists(lower):
                os.symlink(item.name, lower)  # lld looks libraries up by the name written in the objects
        return {'type': 'directory', 'name': name, 'contents': entries}

    roots = [node(str(out / p), str(out / p)) for p in ('VC/include', 'VC/lib', 'Kits/10/Include', 'Kits/10/Lib')]
    (out / 'overlay.yaml').write_text(json.dumps({'version': 0, 'case-sensitive': 'false', 'roots': roots}))
    print(f'MSVC {toolset} and Windows SDK {sdk}: {out}')


if __name__ == '__main__':
    main()
