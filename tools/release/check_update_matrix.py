#!/usr/bin/env python3
"""Check a staged beta and require migration evidence from the original launchers."""
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
import urllib.request
import zipfile
from pathlib import Path

from check_runtime_kit import check
from sign_release import verify

REPO = 'BTr-RJ/HDRemixEnhanced'
API = 'https://api.github.com/repos/' + REPO
BASE = 'https://github.com/' + REPO


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def public(url):
    request = urllib.request.Request(url, headers={'User-Agent': 'HDRemixEnhanced-update-QA'})
    with urllib.request.urlopen(request, timeout=25) as response:
        return json.load(response)


def verify_manifest(path, key):
    signature = bytes.fromhex(path.with_name(path.name + '.sig').read_text('ascii').strip())
    require(verify(key, path.read_bytes(), signature), 'Invalid signature on ' + path.name)


def check_recomp(doc, version):
    require(doc['repo'] == REPO and '{data}/runtime/' + version + '.ready' in doc['prepare']['done']
            and '--install={data}' in doc['prepare']['args'] and '{data}/user' in doc['saves']
            and {x['id'] for x in doc['inputs']} == {'game', 'update'}
            and doc['config'][0]['file'][0]['path'] == '{data}/user/settings.toml',
            'RecompLauncher manifest is incompatible')


def check_windows(archive, version):
    check(archive, version)
    with zipfile.ZipFile(archive) as package, tempfile.TemporaryDirectory() as td:
        prefix = '' if 'recomplauncher.json' in package.namelist() else package.namelist()[0].split('/')[0] + '/'
        check_recomp(json.loads(package.read(prefix + 'recomplauncher.json')), version)
        scripts = [name for name in package.namelist() if name.lower().endswith('.ps1')]
        for name in ('build-local.ps1', 'bootstrap-tools.ps1'):
            require(prefix + name in scripts, 'Missing ' + name)
        for i, name in enumerate(scripts):
            (Path(td) / f'{i}.ps1').write_bytes(package.read(name))
        subprocess.run(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command',
                        '$ErrorActionPreference="Stop"; Get-ChildItem -Filter *.ps1 | ForEach-Object {'
                        '$errors=$null; $tokens=$null; [void][Management.Automation.Language.Parser]::'
                        'ParseFile($_.FullName,[ref]$tokens,[ref]$errors); if($errors){throw $errors[0]}}'],
                       cwd=td, check=True)
        print(len(scripts), 'PowerShell scripts parsed')


def check_candidate(lab, key):
    directory = lab / 'candidata'
    manifest, = directory.glob('*-release.json')
    sums = directory / 'SHA256SUMS.txt'
    for p in (manifest, sums):
        verify_manifest(p, key)
    meta = read(manifest)
    version, tag = meta['version'], meta['tag']
    require(tag == 'v' + version and meta['repository'] == REPO and
            manifest.name == f'HDRemixEnhanced-{tag}-release.json', 'Release mismatch')
    files = meta['packages']
    expected = {platform: 'HDRemixEnhanced-' + tag + suffix for platform, suffix in (
        ('windows', '-windows-x64-bootstrap.zip'), ('linux', '-linux-x64-bootstrap.AppImage'),
        ('android', '-android-arm64.apk'))}
    require(files == expected, 'Unexpected package names')
    pairs = [line.split('  ', 1) for line in sums.read_text('ascii').splitlines()]
    require(len(pairs) == 5 and {n for _, n in pairs} == set(files.values()) |
            {manifest.name, manifest.name + '.sig'}, 'Incomplete signed checksums')
    for digest, name in pairs:
        require(sha(directory / name) == digest, 'Bad checksum for ' + name)
    feed, = read(lab / 'feed.json')
    require(feed['tag_name'] == tag and not feed['draft'] and not feed['prerelease']
            and 'netplay-protocol: ' + str(meta['multiplayer']['packet_protocol']) in feed['body'],
            'Invalid test feed')
    names = {n for _, n in pairs} | {sums.name, sums.name + '.sig'}
    require(len(feed['assets']) == len(names) and {a['name'] for a in feed['assets']} == names,
            'Missing or duplicate asset')
    for item in feed['assets']:
        p = directory / item['name']
        require(item['browser_download_url'] == f'{BASE}/releases/download/{tag}/{p.name}'
                and item['digest'] == 'sha256:' + sha(p) and item['size'] == p.stat().st_size, p.name)
    require({'windows_eos', 'linux_toolchain'} <= meta['dependencies'].keys(), 'Missing dependencies')
    for dep in meta['dependencies'].values():
        url = dep['url']
        require(url.startswith(BASE + '-Sources/releases/download/') and url.endswith('/' + dep['asset']),
                'Unexpected dependency URL')
        release = public(API + '-Sources/releases/tags/' + url.split('/')[-2])
        asset, = [a for a in release['assets'] if a['browser_download_url'] == url]
        require(asset['state'] == 'uploaded' and asset['size'] == dep['size']
                and asset['digest'] == 'sha256:' + dep['sha256'], 'Dependency unavailable ' + dep['asset'])
    check_windows(directory / files['windows'], version)
    linux = lab / 'evidencias-linux'
    if tuple(map(int, version.split('.'))) >= (0, 63, 0):
        packaged = read(linux / 'sdk-appimage.json')
        require(packaged['sha256'] == sha(directory / files['linux']), 'Stale AppImage SDK validation')
        doc = packaged['manifest']
        require(doc['start']['program'] == ['AppRun'] and doc['prepare']['program'] == ['AppRun'],
                'Linux launcher programs must use AppRun')
    else:
        doc = read(linux / 'recomplauncher-linux.json')
    check_recomp(doc, version)
    matrix = read(linux / 'matrix.json')
    require(matrix['kit'] == sha(directory / files['linux']), 'Stale Linux run')
    for binary in ('HDRemixEnhanced', 'ssf2t_eos_bridge', 'ssf2t-setup'):
        require(tuple(map(int, matrix['glibc'][binary].split('.'))) <= (2, 31), binary)
    print('Verified release, feed, dependencies and RecompLauncher', tag)
    return meta, matrix


def check_evidence(folder, version, platform, source):
    trace = (folder / 'launcher.log').read_text(encoding='utf-8-sig')
    before = (folder / 'dados-antes.sha256').read_bytes()
    require(before.strip() and b'game/' in before and before == (folder / 'dados-depois.sha256').read_bytes(),
            'Changed or missing data')
    digests = [(folder / f'runtime-{step}.sha256').read_text().split()[0] for step in ('antes', 'depois')]
    require(all(re.fullmatch('[0-9a-f]{64}', value) for value in digests) and digests[0] != digests[1],
            'No installation')
    for name in ('updates.png', 'novo.png', 'game.png'):
        image = folder / name
        require(image.stat().st_size > 10000 and image.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'), name)
    started = re.findall(r'\[t(\d+)\].* port ' + re.escape(version) + r'(?:\s|$)', trace)
    require(len(set(started)) >= 2, 'Missing restart or game startup')
    if platform == 'windows':
        require(f'Update available: {version} (current {source})' in trace and
                'Update downloaded and verified: ' + version in trace and
                'Update helper started' in trace, 'Missing Windows transaction')
    else:
        build = (folder / 'build.log').read_text(encoding='utf-8', errors='replace')
        require('Packaging the local runtime' in build and 'Success' in build and
                'Configuring done' in build, 'Incomplete build')
        if 'Updated AppImage started' not in trace:
            # A legacy launcher may rotate its log. Bind the reviewed ready screen to this run.
            proof = read(folder / 'ready-screen.json')
            require(proof == {'installed': source, 'target': version, 'state': 'Update ready',
                              'screenshot': sha(folder / 'updates.png')}, 'Missing pre-restart evidence')
        else:
            require(f'Update available: {version} (current {source})' in trace and
                    'Update downloaded and verified: ' + version in trace, 'Missing Linux transaction')


def check_matrix(lab, meta, linux):
    version = meta['version']
    windows = lab / 'evidencias-windows' / 'matriz'
    android = (lab / 'android-feed.log').read_bytes()
    android = android.decode('utf-16' if android.startswith(b'\xff\xfe') else 'utf-8-sig')
    originals = read(lab / 'originais.json')
    failures = []
    count = 0
    cache = lab / 'evidencias-linux/cache'
    win_log = (lab / 'cache-windows.log').read_bytes()
    win_log = win_log.decode('utf-16' if win_log.startswith(b'\xff\xfe') else 'utf-8-sig')
    if ('PASS relocated cache refreshed' not in win_log or
            win_log.count('Refreshing incompatible CMake configuration') != 1):
        failures.append('Windows cache recovery was not confirmed')
    interruption = (cache / 'interrupted.log').read_text(errors='replace')
    if ('Refreshing incompatible CMake configuration' not in interruption or
            'ninja: build stopped' not in interruption or
            'Build failed. See build-cache/linux/last-build.log' not in (cache / 'build.log').read_text(errors='replace') or
            'progress 1.0 Build ready' not in (cache / 'retry.log').read_text(errors='replace') or
            (cache / 'result').read_text().strip() != 'OK'):
        failures.append('Linux cache recovery was not confirmed')
    releases = []
    page = 1
    while True:
        rows = public(API + f'/releases?per_page=100&page={page}')
        releases.extend(r for r in rows if not r['draft'] and r['tag_name'] != meta['tag'])
        if len(rows) < 100:
            break
        page += 1
    require(releases, 'No historical releases')
    for release in releases:
        tag = release['tag_name']
        source = tag.removeprefix('v')
        if source.count('.') == 1:
            source += '.0'
        require(re.fullmatch(r'\d+\.\d+\.\d+', source), 'Review historical tag ' + tag)
        for platform, suffix in (('linux', '.AppImage'), ('windows', '.zip'), ('android', '.apk')):
            matches = [a for a in release['assets'] if a['name'].endswith(suffix)
                       and ('-' + platform + '-') in a['name']]
            require(matches, 'No origin found for ' + platform + ' ' + tag)
            for item in matches:
                name = item['name']
                case = source + ('f' if '-fusefix.' in name else '')
                try:
                    if platform == 'android':
                        require(f" {meta['android_version_code']} {tag} => {meta['packages']['android']} selected, "
                                'native signature and SHA-256 OK, modified sums and missing asset rejected' in android,
                                'No Android feed result')
                    else:
                        path = lab.parent.parent / originals[tag + '/' + name]
                        digest = sha(path)
                        require(item['digest'] == 'sha256:' + digest, 'Origin changed')
                        if platform == 'linux':
                            row = linux['cases'][case]
                            require(row['origin'] == digest, 'Different origin')
                            require(row['status'] == 'completed', row['status'])
                            require(row['version'] == version and tuple(map(int, row['glibc'].split('.'))) <= (2, 31),
                                    'Runtime mismatch')
                            folder = lab / 'evidencias-linux' / case
                            require((folder / 'runtime-depois.sha256').read_text().split()[0] == row['runtime'],
                                    'Wrong Linux runtime')
                        else:
                            folder = windows / case
                            require((folder / 'kit.sha256').read_text().strip() ==
                                    sha(lab / 'candidata' / meta['packages']['windows']), 'Stale Windows run')
                        check_evidence(folder, version, platform, source)
                    count += 1
                    print('PASS', name)
                except (OSError, ValueError, KeyError) as exc:
                    failures.append(f'{name} - {exc}')
    for platform, base, error in (('windows', windows, 'not signed by'),
                                   ('linux', lab / 'evidencias-linux', 'does not match its SHA-256')):
        traces = list(base.glob('*/launcher.log'))
        if not any(error in p.read_text(encoding='utf-8-sig').split(
                'Update downloaded and verified: ' + version)[0] and
                'Update downloaded and verified: ' + version in p.read_text(encoding='utf-8-sig') and
                (p.parent / 'dados-apos-falha.sha256').is_file() and
                (p.parent / 'dados-apos-falha.sha256').read_bytes() == (p.parent / 'dados-antes.sha256').read_bytes()
                for p in traces):
            failures.append('No verified recovery on ' + platform)
    print(count, 'passed,', len(failures), 'blocked')
    if failures:
        raise SystemExit('\n'.join('BLOCK ' + line for line in failures))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('lab', type=Path)
    parser.add_argument('--public-key', required=True, type=Path, help='Trusted Ed25519 public key')
    args = parser.parse_args()
    package, results = check_candidate(args.lab.resolve(), bytes.fromhex(args.public_key.read_text().strip()))
    check_matrix(args.lab.resolve(), package, results)
