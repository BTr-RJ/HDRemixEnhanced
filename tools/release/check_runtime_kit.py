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


def check_launcher(read, names, version, windows):
    m = json.loads(read('recomplauncher.json').decode('utf-8-sig'))
    start = 'HDRemixEnhanced.exe' if windows else 'AppRun'
    setup = 'tools/HDRemixEnhanced-sdk.exe' if windows else 'AppRun'
    required = {start, setup, 'ssf2t-setup.exe', 'build-local.ps1', 'bootstrap-tools.ps1'} if windows else {
        'AppRun', 'usr/bin/HDRemixEnhanced', 'usr/bin/ssf2t-setup', 'build-local-linux.sh', 'build-linux-core.sh'}
    if required - names:
        raise ValueError('Missing launcher files: ' + str(required - names))
    if m['format'] != 1 or m['repo'] != 'BTr-RJ/HDRemixEnhanced':
        raise ValueError('Unexpected SDK format or repository')
    if m['start']['program'] != [start] or m['start'].get('args', []):
        raise ValueError('Incorrect start for ' + start)
    prepare = m['prepare']
    if (prepare['program'] != [setup] or prepare['args'] != [
            '--prepare', '--install={data}', '--game={input:game}', '--title-update={input:update}']
        or {i['id'] for i in m['inputs']} != {'game','update'}
        or set(prepare['done']) != {'{data}/game/default.xex','{data}/game/flog_x360.fpg',
                                    '{data}/game/default.xexp','{data}/runtime/' + version + '.ready'}):
        raise ValueError('Invalid setup command or completion markers')
    # Packs and preferences live under the saved user tree.
    if ('{data}/user' not in m['saves'] or m['config'][0]['file'][0]['path'] != '{data}/user/settings.toml'):
        raise ValueError('Missing persistent user data')


def validate(read, names, version, windows):
    check_launcher(read, names, version, windows)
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
            prefix = ''
            if 'recomplauncher.json' not in archive.namelist():
                folder, = {p.split('/')[0] for p in archive.namelist()}
                prefix = folder + '/'
            elif archive.testzip():
                raise ValueError('Bad ZIP CRC')
            names = [p[len(prefix):] for p in archive.namelist()]
            if len(set(n.casefold() for n in names)) != len(names):
                raise ValueError('Duplicate ZIP entries')
            validate(lambda name: archive.read(prefix + name), set(names), version, True)


def retire_stage(stage, package, version):
    stage = stage.absolute()
    expected = 'HDRemixEnhanced-v' + version + '-windows-x64-bootstrap'
    if (stage.name != expected or package.name != expected + '.zip' or
            stage.resolve() != stage or stage in package.resolve().parents):
        raise ValueError('Unexpected packaging path')
    files = []
    dirs = []
    with zipfile.ZipFile(package) as z:
        for p in stage.rglob('*'):
            if p.resolve() != p or p.is_symlink():
                raise ValueError('Link in stage')
            if p.is_dir():
                dirs.append(p)
                continue
            if p.read_bytes() != z.read(p.relative_to(stage).as_posix()):
                raise ValueError('Stage changed')
            files.append((p,p.stat()))
    for p,st in files:
        if p.resolve() != p or p.stat() != st:
            raise ValueError('Stage changed')
        p.unlink()
    for p in sorted(dirs, key=lambda x: len(x.parts), reverse=True):
        p.rmdir()
    stage.rmdir()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('kit', type=Path)
    parser.add_argument('version')
    parser.add_argument('--retire-stage', type=Path)
    args = parser.parse_args()
    check(args.kit, args.version)
    if args.retire_stage:
        retire_stage(args.retire_stage, args.kit, args.version)
