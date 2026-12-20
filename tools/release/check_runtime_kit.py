#!/usr/bin/env python3
"""Validate files needed at configure time, including EXCLUDE_FROM_ALL sources."""
from pathlib import Path, PurePosixPath
from hashlib import sha256
import argparse
import json
import re
import zipfile


def test_sources(cmake):
    return sorted(set(re.findall(r'\btests/[\w./-]+\.(?:cpp|cc|cxx|c)\b', cmake)))


def validate(read, names, version, windows):
    cmake = read('source/CMakeLists.txt').decode()
    if 'project(ssf2t_hd_remix VERSION ' + version + ' LANGUAGES' not in cmake:
        raise ValueError('CMake project version mismatch')
    required = set(test_sources(cmake))
    required.update(['src/update_config.cpp', 'src/updater/update_controller.cpp',
                     'tools/codegen.ps1', 'third_party/trg-launcher/CMakeLists.txt'])
    missing = sorted(p for p in required if 'source/' + p not in names)
    if missing:
        raise ValueError('Missing CMake inputs: ' + ', '.join(missing))
    if windows:
        metadata = json.loads(read('build-kit.json'))
        if metadata['version'] != version or metadata['format'] != 1:
            raise ValueError('Invalid kit version or format')
        seen = set()
        for row in metadata['files']:
            path = row['path']
            if (path.casefold() in seen or '\\' in path or ':' in path or
                    PurePosixPath(path).is_absolute() or '..' in PurePosixPath(path).parts):
                raise ValueError('Invalid or duplicate kit path: ' + path)
            seen.add(path.casefold())
            if sha256(read('source/' + path)).hexdigest() != row['sha256']:
                raise ValueError('Kit checksum mismatch: ' + path)
        if not required.issubset({r['path'] for r in metadata['files']}):
            raise ValueError('CMake sources missing from build-kit.json')
    elif read('version').decode().strip() != version:
        raise ValueError('AppImage version mismatch')
    print('Verified kit', version, 'including', len(test_sources(cmake)), 'CMake test sources')


def check(path, version):
    if path.is_dir():
        names = {p.relative_to(path).as_posix() for p in path.rglob('*') if p.is_file()}
        validate(lambda name: (path / name).read_bytes(), names, version, 'build-kit.json' in names)
    else:
        with zipfile.ZipFile(path) as archive:
            prefix, = {p.split('/')[0] for p in archive.namelist()}
            names = [p[len(prefix)+1:] for p in archive.namelist()]
            if len(set(n.casefold() for n in names)) != len(names):
                raise ValueError('Duplicate ZIP entries')
            validate(lambda name: archive.read(prefix + '/' + name), set(names), version, True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('kit', type=Path)
    parser.add_argument('version')
    args = parser.parse_args()
    check(args.kit, args.version)
