#!/usr/bin/env python3
"""Validate staged Linux scripts, optionally normalizing a disposable staging tree."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile


ENTRY_POINTS = {
    'AppRun': b'#!/bin/sh',
    'build-local-linux.sh': b'#!/bin/bash',
    'build-linux-core.sh': b'#!/bin/bash',
    'container-focal.sh': b'#!/usr/bin/env bash',
}
SHELLS = {b'/bin/sh': '/bin/sh', b'/usr/bin/sh': '/bin/sh', b'/usr/bin/env sh': '/bin/sh',
          b'/bin/bash': '/bin/bash', b'/usr/bin/bash': '/bin/bash', b'/usr/bin/env bash': '/bin/bash'}


def check_scripts(root, normalize):
    for name in ENTRY_POINTS:
        entry = root / name
        if entry.is_symlink() or not entry.is_file():
            raise SystemExit(f'Missing regular shell entry point: {entry}')

    count = 0
    for path in root.rglob('*'):
        if path.is_symlink() or not path.is_file():
            continue
        with path.open('rb') as stream:
            header = stream.readline(256).rstrip(b'\r\n')
        command = header[2:].strip() if header.startswith(b'#!') else b''
        parts = command.split()
        shell = b' '.join(parts[:2] if parts and parts[0] == b'/usr/bin/env' else parts[:1])
        expected = ENTRY_POINTS.get(path.relative_to(root).as_posix())
        if not (expected or path.suffix in ('.sh', '.bash') or shell in SHELLS):
            continue
        if expected and header != expected:
            raise SystemExit(f'{path}: expected {expected.decode("ascii")}')
        if parts and shell not in SHELLS:
            raise SystemExit(f'{path}: unknown shell interpreter in shebang')
        content = path.read_bytes()
        if normalize and b'\r\n' in content:
            content = content.replace(b'\r\n', b'\n')
            path.write_bytes(content)
        if b'\r' in content or b'\0' in content or not content.endswith(b'\n'):
            raise SystemExit(f'{path}: expected text with LF line endings')
        subprocess.run([SHELLS.get(shell, '/bin/bash'), '-n', '--', path], check=True)
        if normalize and path.parent == root and path.name in ENTRY_POINTS:
            path.chmod(path.stat().st_mode | 0o111)
        count += 1
    print(f'{count} Linux shell scripts checked')


def check_appimage(image, trusted_build=False, evidence=None):
    # Read the SquashFS payload of the release's x86-64 AppImage without executing the image.
    with image.open('rb') as stream:
        header = stream.read(64)
        if len(header) != 64 or not header.startswith(b'\x7fELF\x02\x01') or header[8:11] != b'AI\x02':
            raise SystemExit(f'{image}: expected a 64-bit AppImage type 2')
        section_table = struct.unpack_from('<Q', header, 40)[0]
        section_size, section_count = struct.unpack_from('<HH', header, 58)
        offset = section_table + section_size * section_count
        stream.seek(offset)
        if stream.read(4) != b'hsqs':
            raise SystemExit(f'{image}: missing SquashFS payload')
    with tempfile.TemporaryDirectory(prefix='hdremix-scripts-') as work:
        root = Path(work) / 'AppDir'
        if trusted_build:
            # Only for images produced locally on builders without unsquashfs.
            subprocess.run([image.resolve(), '--appimage-extract'], cwd=work,
                           stdout=subprocess.DEVNULL, check=True)
            root = Path(work) / 'squashfs-root'
        else:
            subprocess.run(['unsquashfs', '-quiet', '-no-progress', '-no-xattrs', '-offset', str(offset),
                            '-dest', root, image], check=True)
        check_scripts(root, False)
        from check_runtime_kit import check
        version = (root / 'version').read_text().strip()
        if image.name != 'HDRemixEnhanced-v' + version + '-linux-x64-bootstrap.AppImage':
            raise ValueError('Unexpected Linux catalog name')
        check(root, version)
        if version in ('0.65.0', '0.70.0') and (root / 'source/eos/eos-live-client.json').is_file():
            from character_delivery import verify
            verify(root, 'linux')
        for name in ('AppRun', 'usr/bin/HDRemixEnhanced', 'usr/bin/ssf2t-setup', 'build-local-linux.sh', 'build-linux-core.sh'):
            path = root / name
            if path.is_symlink() or not path.stat().st_mode & 0o111:
                raise ValueError('Missing executable ' + name)
        if evidence:
            with image.open('rb') as stream:
                digest = hashlib.file_digest(stream, 'sha256').hexdigest()
            manifest = root / 'recomplauncher.json'
            if manifest.is_symlink():
                raise ValueError('Expected a regular manifest')
            record = {'sha256': digest, 'manifest': json.loads(manifest.read_bytes())}
            evidence.write_text(json.dumps(record, indent=2), encoding='utf8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path)
    parser.add_argument('--normalize', action='store_true', help='convert CRLF in a disposable staging tree')
    parser.add_argument('--trusted-build', action='store_true', help='execute a locally built image to extract it')
    parser.add_argument('--evidence', type=Path, help='write packaged SDK manifest and image digest')
    args = parser.parse_args()
    if args.path.is_dir():
        check_scripts(args.path, args.normalize)
    elif args.normalize:
        parser.error('--normalize requires a staging directory')
    else:
        check_appimage(args.path, args.trusted_build, args.evidence)
