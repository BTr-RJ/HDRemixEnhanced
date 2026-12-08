#!/usr/bin/env python3
"""Casual EOS match (Direct route) between two PCs, one game per PC. Same file on Linux and Windows, stdlib only.

  run       one side of the real match: pairs the two PCs, starts the EOS bridge and the game, collects the evidence
  validate  starts the game with exactly the `run` parameters against a local stand-in bridge (no EOS, no credentials)
  rehearse  two games on this PC through a stand-in bridge, menus driven by file pads, up to Results (no EOS)
  manifest  prints the source revision both builds must share
  facts     records a build's revision and hashes in build-facts.json, for a folder without sources (--facts)
  compare   compares two summary.json files

EOS values come from a local JSON file (--config or SSF2T_EOS_CONFIG; same fields as tools/eos-phase3a.example.json).
They reach only the bridge process, through its environment; this script never prints or writes them.

Per-frame checksums and the hit-effect gate come from the game's own SSF2T_EOS_RANKED_TRACE=ring diagnostic, dumped
on request every few frames, so the game binary needs no change.
"""
import argparse, hashlib, hmac, json, os, random, re, secrets, select, socket, subprocess, sys, threading, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WINDOWS = os.name == 'nt'
GGPO_COMMIT = 'f060cb0ce4421efbd518530f86d656ec2795d7db'  # GGPO-Next v1.0.0
TU_VERSION = '0.0.2.3'
HIT_GATE_CALLER = '823CEA40'  # TitleUpdate023Netplay::kGateHitEffect
GAME_FILES = {'default.xex': '6e1c2f9ed7d1102a311a5f5626563527eda5f85b2fbe8db8405b866ded3f31ee',  # base 0.0.1.3
              'default.xexp': 'a2e8e66b482c5d3a0d3a5d3f67a3cecb7a12ce1f6189196694fd3e765910606c'}  # Title Update
CONFIRM_LAG = 16  # frames behind the dump that can no longer be rolled back (2 * GGPO_MAX_PREDICTION_FRAMES)
CONFIG_FIELDS = ('ProductId', 'SandboxId', 'DeploymentId', 'ClientId', 'ClientSecret')
MARKER = re.compile(r'puid|[0-9a-f]{16}-listening')


class Failure(Exception):
    pass


def say(text):
    print(time.strftime('%H:%M:%S'), text, flush=True)


def sha256(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def write_atomic(path, text):
    pending = path.with_name(path.name + '.tmp')
    pending.write_bytes(text.encode())
    for attempt in range(40):
        try:
            os.replace(pending, path)
            return
        except PermissionError:  # Windows: the reader still has the old file open
            time.sleep(0.01)
    os.replace(pending, path)


# ---- source revision --------------------------------------------------------------------------------------------

def tree_hash(entries):
    """entries: (name, path). Text files hash with LF line endings so a CRLF checkout matches an LF one."""
    digest = hashlib.sha256()
    for name, path in sorted(entries):
        data = path.read_bytes()
        if b'\0' not in data[:8192]:
            data = data.replace(b'\r\n', b'\n')
        digest.update(f'{name}\0{hashlib.sha256(data).hexdigest()}\n'.encode())
    return digest.hexdigest()


def files_under(root, name):
    top = root / name
    if top.is_file():
        return [(name, top)]
    return [(f'{name}/{p.relative_to(top).as_posix()}', p) for p in top.rglob('*')
            if p.is_file() and '__pycache__' not in p.parts]


def generated_dir(root, override):
    candidates = [Path(override)] if override else [root / 'generated', root.parent / 'phase0-v0.4.0' / 'generated']
    for path in candidates:
        try:
            if (path / 'tu').is_dir() and (path / 'base').is_dir():
                return path
        except OSError:  # unreadable link on some NTFS mounts
            pass
    raise Failure('generated code not found; pass --generated <dir with base/ and tu/>')


def revisions(root, generated):
    game = []
    for name in ('CMakeLists.txt', 'CMakePresets.json', 'cmake', 'src', 'third_party'):
        if not (root / name).exists():
            raise Failure(f'{root} has no {name}')
        game += files_under(root, name)
    gen = generated_dir(root, generated)
    game += [(f'generated/{p.relative_to(gen).as_posix()}', p) for p in gen.rglob('*') if p.is_file()]
    bridge = [(n, root / n) for n in ('tools/eos-p2p-bridge.cpp', 'src/online/eos_menu_link.h', 'src/online/eos_ranked.h',
                                      'src/online/ranked.h', 'src/updater/json.cpp', 'src/updater/json.h')
              if (root / n).exists()]
    return {'game_revision': tree_hash(game), 'game_files': len(game), 'bridge_revision': tree_hash(bridge),
            'runner': tree_hash([('runner', Path(__file__).resolve())])}


# ---- local facts ------------------------------------------------------------------------------------------------

def load_config(path, role, dev_auth):
    path = path or os.environ.get('SSF2T_EOS_CONFIG')
    if not path:
        raise Failure('pass --config <local JSON> or set SSF2T_EOS_CONFIG')
    try:
        data = json.loads(Path(path).read_text(encoding='utf-8-sig'))
    except (OSError, ValueError):
        raise Failure('the EOS config file is missing or is not valid JSON') from None
    if not isinstance(data, dict):
        raise Failure('the EOS config must be a JSON object')
    for name in CONFIG_FIELDS:
        if not isinstance(data.get(name), str) or not data[name].strip():
            raise Failure(f'EOS config: field {name} is empty or missing')
    address = dev_auth or os.environ.get('SSF2T_EOS_DEV_AUTH_ADDRESS') or data.get('DevAuthAddress')
    if not isinstance(address, str) or not re.fullmatch(r'[A-Za-z0-9._-]+:\d{1,5}', address):
        raise Failure('Dev Auth address must be host:port (--dev-auth, SSF2T_EOS_DEV_AUTH_ADDRESS or DevAuthAddress)')
    # One credential per PC: DevAuthCredential, or DevAuthCredentials [host, guest] as in the older two-game runner.
    credential = data.get('DevAuthCredential')
    if not credential:
        pair = data.get('DevAuthCredentials')
        if isinstance(pair, list) and len(pair) == 2:
            if pair[0] == pair[1]:
                raise Failure('EOS config: the two DevAuthCredentials must differ')
            credential = pair[0 if role == 'host' else 1]
    if not isinstance(credential, str) or not credential.strip():
        raise Failure('EOS config: set DevAuthCredential or DevAuthCredentials [host, guest]')
    if data.get('ProvisionMissingUsers'):
        raise Failure('EOS config: ProvisionMissingUsers must be false for a lobby match')
    return {**{n: data[n] for n in CONFIG_FIELDS}, 'address': address, 'credential': credential}


def secret_values(config):
    return {**{n: config[n] for n in CONFIG_FIELDS}, 'DevAuthCredential': config['credential']}


def leaked_fields(directory, config):
    found = set()
    for path in Path(directory).rglob('*'):
        if not path.is_file() or path.stat().st_size > 64 << 20:
            continue
        data = path.read_bytes()
        scope_file = path.name in ('ranked-ledger.txt', 'epic-login-scope.txt')  # the ledger and sign-in scope name the deployment on purpose
        for name, value in secret_values(config).items():
            if scope_file and name in ('ProductId', 'SandboxId', 'DeploymentId'):
                continue  # public identifiers, never the client secret or the credential
            if len(value) >= 6 and value.encode() in data:
                found.add(f'{name} em {path.relative_to(directory).as_posix()}')
    return sorted(found)


def build_facts(build_dir, ggpo_source, git):
    cache = Path(build_dir) / 'CMakeCache.txt'
    if not cache.is_file():
        raise Failure(f'no CMakeCache.txt in {build_dir}; pass --build-dir')
    values = dict(re.findall(r'^([A-Za-z0-9_]+):[A-Z]+=(.*?)\r?$', cache.read_text(errors='replace'), re.M))
    if values.get('SSF2T_GGPO_SYNCTEST') != 'ON':
        raise Failure('this build has SSF2T_GGPO_SYNCTEST off: it has no GGPO fight driver')
    if values.get('SSF2T_TITLE_UPDATE_IMAGE') != 'ON':
        raise Failure('this build was not configured with SSF2T_TITLE_UPDATE_IMAGE=ON')
    version_file = Path(values.get('GGPO_DIR', '')) / 'GGPOConfigVersion.cmake'
    if not version_file.is_file():
        version_file = version_file.with_name('ggpo-config-version.cmake')
    if not version_file.is_file():
        raise Failure('GGPO package version file not found under GGPO_DIR')
    match = re.search(r'set\(PACKAGE_VERSION\s+"([^"]+)"\)', version_file.read_text())
    if not match or match[1] != '1.0.0':
        raise Failure(f'this build uses GGPO {match[1] if match else "?"}, not 1.0.0')
    if not ggpo_source:
        raise Failure('pass --ggpo-source <GGPO-Next checkout the library was built from>')
    try:
        commit = subprocess.run([git, '-c', f'safe.directory={Path(ggpo_source).resolve().as_posix()}', '-C',
                                 str(ggpo_source), 'rev-parse', 'HEAD'], capture_output=True, text=True,
                                check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        raise Failure('could not read the GGPO-Next commit (git missing? pass --git)') from None
    if commit != GGPO_COMMIT:
        raise Failure(f'GGPO-Next checkout is at {commit}, expected v1.0.0 {GGPO_COMMIT}')
    return {'ggpo_commit': commit, 'ggpo_version': match[1]}


# ---- pair channel between the two PCs ---------------------------------------------------------------------------

class Pair:
    """JSON lines over TCP, each authenticated with a key derived from the pair code and both nonces. It carries
    build facts, EOS bridge rendezvous markers and checksums; never EOS credentials."""

    def __init__(self, sock, code, is_host):
        self.sock, self.buffer, self.inbox, self.sent, self.received = sock, b'', [], 0, 0
        self.mine, self.theirs = ('host', 'guest') if is_host else ('guest', 'host')
        sock.settimeout(30)
        nonce = secrets.token_hex(16)
        sock.sendall(nonce.encode() + b'\n')
        while b'\n' not in self.buffer:
            self._fill()
            if len(self.buffer) > 200:
                raise Failure('pair: unexpected greeting')
        other, self.buffer = self.buffer.split(b'\n', 1)
        nonces = (nonce, other.decode()) if is_host else (other.decode(), nonce)
        self.key = hmac.new(code.encode(), '|'.join(nonces).encode(), 'sha256').digest()
        self.send(type='ready')
        self.wait('ready', 30)

    def _fill(self):
        data = self.sock.recv(65536)
        if not data:
            raise Failure('pair: the other PC closed the connection')
        self.buffer += data
        if len(self.buffer) > 32 << 20:
            raise Failure('pair: message too large')

    def _mac(self, side, count, payload):
        return hmac.new(self.key, f'{side}|{count}|'.encode() + payload, 'sha256').hexdigest().encode()

    def send(self, **message):
        payload = json.dumps(message, separators=(',', ':')).encode()
        self.sock.sendall(payload + b'\t' + self._mac(self.mine, self.sent, payload) + b'\n')
        self.sent += 1

    def poll(self, seconds=0):
        if select.select([self.sock], [], [], seconds)[0]:
            self._fill()
        while b'\n' in self.buffer:
            line, self.buffer = self.buffer.split(b'\n', 1)
            payload, _, mac = line.rpartition(b'\t')
            if not hmac.compare_digest(mac, self._mac(self.theirs, self.received, payload)):
                raise Failure('pair: bad signature (different pair codes?)')
            self.received += 1
            self.inbox.append(json.loads(payload))
        return self.inbox

    def take(self, kind):
        for index, message in enumerate(self.inbox):
            if message.get('type') == kind:
                return self.inbox.pop(index)
        return None

    def wait(self, kind, seconds, idle=None):
        end = time.time() + seconds
        while time.time() < end:
            message = self.take(kind)
            if message:
                return message
            if idle:
                idle()
            self.poll(0.05)
        raise Failure(f'pair: timeout waiting for "{kind}" from the other PC')


def open_pair(role, listen, connect, code):
    if role == 'host':
        address, _, port = (listen or '').rpartition(':')
        if not port.isdigit():
            raise Failure('host: pass --listen [IP:]PORT')
        with socket.socket() as server:
            server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            server.bind((address or '0.0.0.0', int(port)))
            server.listen(1)
            server.settimeout(600)
            say(f'esperando o convidado na porta {port}')
            sock = server.accept()[0]
    else:
        address, _, port = (connect or '').rpartition(':')
        if not address or not port.isdigit():
            raise Failure('guest: pass --connect HOST_IP:PORT')
        end = time.time() + 600
        while True:
            try:
                sock = socket.create_connection((address, int(port)), timeout=5)
                break
            except OSError:
                if time.time() > end:
                    raise Failure('guest: could not reach the host PC') from None
                time.sleep(1)
    return Pair(sock, code, role == 'host')


class Markers:
    """The two bridges rendezvous through files (PUID, "listening"); this carries them between the PCs."""

    def __init__(self, own, peer, pair):
        self.own, self.peer, self.pair, self.done = own, peer, pair, set()

    def sync(self):
        for path in self.own.iterdir():
            if path.name in self.done or not MARKER.fullmatch(path.name):
                continue
            try:
                value = path.read_text().strip()
            except OSError:
                continue
            if value:
                self.pair.send(type='marker', name=path.name, value=value)
                self.done.add(path.name)
        self.pair.poll()
        while (message := self.pair.take('marker')) is not None:
            name, value = str(message.get('name')), str(message.get('value'))
            valid = re.fullmatch(r'[0-9a-fA-F]{32}', value) if name == 'puid' else value == '1'
            if not MARKER.fullmatch(name) or not valid:
                raise Failure('pair: invalid rendezvous marker')
            write_atomic(self.peer / name, value + '\n')


# ---- one side ---------------------------------------------------------------------------------------------------

def free_udp_ports(count):
    sockets = [socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(count)]
    try:
        for s in sockets:
            s.bind(('127.0.0.1', 0))
        return [s.getsockname()[1] for s in sockets]
    finally:
        for s in sockets:
            s.close()


def clean_env():
    return {k: v for k, v in os.environ.items() if not k.upper().startswith(('SSF2T_EOS', 'SSF2T_PHASE1B'))}


def shm_files():
    return set(Path('/dev/shm').glob('xenia_memory_*')) if not WINDOWS and Path('/dev/shm').is_dir() else set()


def mapped_shm():
    names = set()
    for maps in Path('/proc').glob('[0-9]*/maps'):
        try:
            names.update(re.findall(r'/dev/shm/(xenia_memory_\S+)', maps.read_text()))
        except OSError:
            pass
    return names


class Side:
    def __init__(self, out, role):
        self.role, self.out = role, Path(out).resolve()
        if self.out.exists() and any(self.out.iterdir()):
            raise Failure(f'result directory is not empty: {self.out}')
        self.eos, self.peer, self.profile = self.out / 'eos', self.out / 'peer', self.out / 'profile'
        for path in (self.eos, self.peer, self.profile):
            path.mkdir(parents=True, exist_ok=True)
        self.log = self.out / 'game.log'
        # game = the game's control socket, bridge = where it reaches the bridge, ggpo / ggpo_bridge likewise for GGPO.
        self.port = dict(zip(('game', 'bridge', 'ggpo', 'ggpo_bridge'), free_udp_ports(4)))
        self.bridge = self.game = None
        self.log_offset, self.lines = 0, []
        self.checksums, self.events, self.inconsistent = {}, {}, set()
        self.started = self.synchronized = False
        self.closed = self.closed_at = self.telemetry = self.desync = None
        self.shm_before = set()
        self.last_dump_request = 0.0

    def bridge_env(self, config, route):
        env = clean_env()
        env.update({
            'SSF2T_EOS_PRODUCT_ID': config['ProductId'], 'SSF2T_EOS_SANDBOX_ID': config['SandboxId'],
            'SSF2T_EOS_DEPLOYMENT_ID': config['DeploymentId'], 'SSF2T_EOS_CLIENT_ID': config['ClientId'],
            'SSF2T_EOS_CLIENT_SECRET': config['ClientSecret'], 'SSF2T_EOS_DEV_AUTH_ADDRESS': config['address'],
            'SSF2T_EOS_DEV_AUTH_CREDENTIAL': config['credential'], 'SSF2T_EOS_PROVISION_MISSING_USERS': '0',
            'SSF2T_EOS_ROUTE': route, 'SSF2T_EOS_LOBBY_ROLE': 'owner' if self.role == 'host' else 'guest',
            'SSF2T_EOS_GUEST': 'tu023',  # the build facts require a TU023 build; the game log confirms it
            'SSF2T_EOS_CASUAL': '0', 'SSF2T_EOS_MENU': 'casual', 'SSF2T_EOS_GGPO_PORT': str(self.port['ggpo']),
            'SSF2T_EOS_GGPO_BRIDGE': str(self.port['ggpo_bridge'])})
        return env

    def start_bridge(self, exe, config, route, bucket):
        exe = Path(exe).resolve()
        self.bridge = subprocess.Popen(
            [str(exe), str(self.port['bridge']), str(self.port['game']), str(self.eos), str(self.peer), bucket],
            cwd=exe.parent, env=self.bridge_env(config, route), stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))

    def game_env(self, extra=None):
        env = clean_env()  # no EOS identifiers or credentials ever reach the game
        env.update({'SSF2T_DEVELOPER': '1', 'SSF2T_EOS_MENU_CONTROL': str(self.eos),
                    'SSF2T_EOS_MENU_PORT': str(self.port['game']), 'SSF2T_EOS_GGPO_PORT': str(self.port['ggpo']),
                    'SSF2T_EOS_GGPO_BRIDGE': str(self.port['ggpo_bridge']), 'SSF2T_EOS_RANKED_TRACE': 'ring'})
        env.update(extra or {})
        return env

    def game_args(self, game_data):
        return [f'--game_data_root={Path(game_data).resolve()}', f'--user_data_root={self.profile}',
                f'--log_file={self.log}', '--ssf2t_skip_launcher=true', '--ssf2t_skip_intro=true',
                '--ssf2t_online_enabled=true', '--ssf2t_netplay_role=off']

    def start_game(self, exe, game_data, extra_env=None, extra_args=()):
        exe = Path(exe).resolve()
        self.shm_before = shm_files()
        self.game = subprocess.Popen([str(exe), *self.game_args(game_data), *extra_args], cwd=exe.parent,
                                     env=self.game_env(extra_env), stdin=subprocess.DEVNULL,
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def bridge_log(self):
        try:
            return (self.eos / 'eos.log').read_text(errors='replace').splitlines()
        except OSError:
            return []

    def check_bridge(self):
        if self.bridge and self.bridge.poll() is not None:
            errors = [line for line in self.bridge_log() if line.startswith('error=')]
            raise Failure(f'EOS bridge exited rc={self.bridge.returncode} {errors[-1] if errors else "(no error line)"}')

    def read_log(self):
        try:
            with open(self.log, 'rb') as stream:
                stream.seek(self.log_offset)
                data = stream.read()
        except OSError:
            return
        complete = data[:data.rfind(b'\n') + 1]
        self.log_offset += len(complete)
        for line in complete.decode(errors='replace').splitlines():
            self.lines.append(line)
            if 'EOS GGPO fight started' in line:
                self.started = True
            elif 'EOS GGPO fight synchronized' in line:
                self.synchronized = True
            elif 'EOS GGPO desync' in line:
                self.desync = self.desync or line.split('EOS GGPO ', 1)[1]
            elif self.closed is None and (m := re.search(
                    r'EOS GGPO fight closed frames=(\d+) restores=(\d+) replay=(\d+) checksums=(\d+) mismatches=(\d+)',
                    line)):
                self.closed = dict(zip(('frames', 'restores', 'replay', 'checksums', 'mismatches'), map(int, m.groups())))
                self.closed_at = time.time()
            elif self.started and self.telemetry is None and (m := re.search(
                    r'fight telemetry end started=(\w+) completed=(\w+) winner=(\S+) wins=(\S+) guest=(\S+)', line)):
                self.telemetry = dict(zip(('started', 'completed', 'winner', 'wins', 'guest'), m.groups()))

    def found(self, text):
        return any(text in line for line in self.lines)

    def harvest(self, final=False):
        for ring in list(self.eos.glob('manual-ring-*.txt')):
            rand = ring.with_name(ring.name.replace('manual-ring-', 'manual-rand-'))
            try:
                # The ring file is closed after the rand file; give both a moment to be complete.
                if not rand.exists() or (not final and time.time() - ring.stat().st_mtime < 0.15):
                    continue
                self.add_ring(ring.read_text(errors='replace'))
                self.add_rand(rand.read_text(errors='replace'))
                ring.unlink()
                rand.unlink()
            except OSError:
                continue

    def add_ring(self, text):
        header = re.search(r'current=(\d+) ', text)
        if not header:
            return
        limit = int(header[1]) - CONFIRM_LAG
        for m in re.finditer(r'^F (\d+) .*? saves=(\d+) save_op=\S+ first_ck=\w+ ck=([0-9A-F]{8}) ', text, re.M):
            frame, saves, value = int(m[1]), int(m[2]), m[3]
            if saves and frame <= limit and self.checksums.setdefault(frame, value) != value:
                self.inconsistent.add(frame)

    def add_rand(self, text):
        for m in re.finditer(r'^(\d+) f=(-?\d+) (\S) ([GT]) lr=(\w{8}) (\w+)', text, re.M):
            if m[5] == HIT_GATE_CALLER or m[4] == 'T':
                self.events[int(m[1])] = (int(m[2]), m[3], m[4], m[5])

    def tick(self):
        self.read_log()
        if self.closed is None:
            now = time.time()
            if now - self.last_dump_request >= 0.2:  # the game consumes it every 8 frames and writes a 64 frame window
                self.last_dump_request = now
                try:
                    (self.eos / 'ring-dump').touch()
                except OSError:
                    pass
        self.harvest()
        if self.game and self.game.poll() is not None and self.closed is None:
            raise Failure(f'the game exited rc={self.game.returncode} before the fight closed; see {self.log}')

    def finished(self):
        return self.closed is not None and (self.telemetry is not None or time.time() - self.closed_at > 20)

    def summary(self):
        self.read_log()
        self.harvest(final=True)
        events = self.events.values()
        bridge = self.bridge_log()
        return {
            'role': self.role,
            'tu_confirmed': self.found(f'Game executable: version {TU_VERSION}'),
            'fight': self.closed, 'results': self.telemetry, 'desync': self.desync,
            'checksums': {str(k): v for k, v in sorted(self.checksums.items())},
            'inconsistent_frames': sorted(self.inconsistent),
            'hit_gate_replay': sum(1 for f, mode, kind, lr in events if kind == 'G' and lr == HIT_GATE_CALLER and mode == 'P'),
            'hit_gate_normal': sum(1 for f, mode, kind, lr in events if kind == 'G' and lr == HIT_GATE_CALLER and mode == 'N'),
            'hit_gate_replay_frames': sorted({f for f, mode, kind, lr in events
                                              if kind == 'G' and lr == HIT_GATE_CALLER and mode == 'P'}),
            'fade_tick_replay': sum(1 for f, mode, kind, lr in events if kind == 'T'),
            'route': sorted({line[6:] for line in bridge if line.startswith('route=')}),
        }

    def stop_bridge(self, seconds=12):
        if self.bridge and self.bridge.poll() is None:
            (self.eos / 'stop').touch()
            try:
                self.bridge.wait(seconds)
            except subprocess.TimeoutExpired:
                self.bridge.kill()

    def stop_game(self):
        if not self.game:
            return
        if self.game.poll() is None:
            self.game.terminate()
            try:
                self.game.wait(15)
            except subprocess.TimeoutExpired:
                self.game.kill()
                self.game.wait(10)
        # A terminated game leaves its guest memory in /dev/shm; a full tmpfs ends the next one with SIGBUS.
        if new := shm_files() - self.shm_before:
            used = mapped_shm()
            for path in new:
                if path.name not in used:
                    path.unlink(missing_ok=True)


# ---- verdict ----------------------------------------------------------------------------------------------------

def compare(a, b):
    ca, cb = ({int(k): v for k, v in s['checksums'].items()} for s in (a, b))
    common = sorted(ca.keys() & cb.keys())
    mismatched = [f for f in common if ca[f] != cb[f]]
    last = common[-1] if common else -1
    missing = [f for f in range(last + 1) if f not in ca or f not in cb]
    problems, incomplete = [], []
    for s in (a, b):
        who = s['role']
        if s['desync'] or (s['fight'] or {}).get('mismatches'):
            problems.append(f'{who}: o jogo detectou desync')
        if s['inconsistent_frames']:
            problems.append(f'{who}: {len(s["inconsistent_frames"])} frames confirmados mudaram entre dumps')
        if not s['tu_confirmed']:
            incomplete.append(f'{who}: TU {TU_VERSION} não confirmado no log')
        if not s['fight'] or not s['fight']['checksums']:
            incomplete.append(f'{who}: luta GGPO sem fechamento ou sem checksums comparados')
        if not s['results'] or s['results']['completed'] != 'true':
            incomplete.append(f'{who}: não chegou a Results')
    if a['results'] and b['results'] and a['results']['winner'] != b['results']['winner']:
        problems.append('vencedores diferentes')
    if mismatched:
        problems.append(f'checksums divergem; primeiro frame {mismatched[0]}')
    if not common:
        incomplete.append('nenhum frame confirmado em comum')
    elif missing:
        incomplete.append(f'{len(missing)} frames sem dump entre 0 e {last} (primeiro {missing[0]})')
    return {'verdict': 'REPROVADO' if problems else 'INCOMPLETO' if incomplete else 'APROVADO',
            'problems': problems, 'incomplete': incomplete, 'compared_frames': len(common), 'last_compared_frame': last,
            'mismatched_frames': len(mismatched), 'first_mismatch': mismatched[0] if mismatched else None,
            'hit_gate_replay': {a['role']: a['hit_gate_replay'], b['role']: b['hit_gate_replay']}}


def report(result, a, b):
    lines = [f'VEREDITO: {result["verdict"]}']
    lines += [f'  problema: {p}' for p in result['problems']] + [f'  incompleto: {p}' for p in result['incomplete']]
    lines.append(f'frames confirmados comparados: {result["compared_frames"]} (0..{result["last_compared_frame"]}), '
                 f'divergentes: {result["mismatched_frames"]}')
    for s in (a, b):
        lines.append(f'{s["role"]}: luta={s["fight"]} results={s["results"]} rota={s["route"]}')
        lines.append(f'{s["role"]}: gate de golpe em replay={s["hit_gate_replay"]} (normal={s["hit_gate_normal"]}), '
                     f'fade tick em replay={s["fade_tick_replay"]}')
    if not any(result['hit_gate_replay'].values()):
        lines.append('GATE DE GOLPE NÃO EXERCITADO EM REPLAY: rodada vale como integração; validação do gate pendente.')
    else:
        lines.append('gate de golpe passou por replay (ver hit_gate_replay_frames no summary.json).')
    return '\n'.join(lines)


# ---- stand-in bridge (validate / rehearse only) -----------------------------------------------------------------

class FakeBridge(threading.Thread):
    """Answers the game's menu mailbox the way eos-p2p-bridge does and relays the datagrams between two local games.
    It exercises the game side and this script; it says nothing about EOS."""

    def __init__(self, sides, delay_ms=0, jitter_ms=0):
        super().__init__(daemon=True)
        self.sides, self.delay, self.jitter = sides, delay_ms / 1000, jitter_ms / 1000
        self.stopping = threading.Event()
        self.hello, self.requests = {}, {s.role: 1 for s in sides}
        self.events = {s.role: 1 for s in sides}
        self.match, self.hosted, self.qos = secrets.token_hex(8), False, ''
        self.connected, self.queue, self.datagrams = False, [], {'control': 0, 'ggpo': 0}
        self.sockets = {}
        for side in sides:
            for kind, key in (('control', 'bridge'), ('ggpo', 'ggpo_bridge')):
                sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                sock.bind(('127.0.0.1', side.port[key]))
                sock.setblocking(False)
                self.sockets[sock] = (side, kind)

    def event(self, side, body):
        write_atomic(side.eos / f'event-{self.events[side.role]}', body)
        self.events[side.role] += 1

    def serve(self, side):
        path = side.eos / f'request-{self.requests[side.role]}'
        try:
            request = json.loads(path.read_text())
        except (OSError, ValueError):
            return
        self.requests[side.role] += 1
        path.unlink(missing_ok=True)
        op, seq = request.get('op'), request.get('seq')
        reply = {'re': seq, 'code': 'ok'}
        if op == 'hello':
            self.hello[side.role] = sorted(request)  # the game sends only op and seq to an EOS menu bridge
            reply['friend_code'] = 'EOS-P1' if side.role == 'host' else 'EOS-P2'
        elif op == 'friends.list':
            reply['friends'] = []
        elif op == 'pm.host':
            self.hosted, self.qos = True, request.get('qos') or self.qos
            reply['session'] = self.match
        elif op == 'pm.search':
            reply['sessions'] = [{'session': self.match, 'player': 'EOS-P1', 'name': 'EOS P1', 'guest': 'tu023', 'build': 3,
                                  'slots': 2, 'platform': 'Windows', 'version': TU_VERSION, 'qos': self.qos}] if self.hosted else []
        elif op == 'pm.join':
            self.connect(seq)
            return
        self.event(side, json.dumps(reply, separators=(',', ':')))

    def connect(self, join_seq):
        self.connected = True
        for side in self.sides:
            host = side.role == 'host'
            other = 'EOS-P2' if host else 'EOS-P1'
            head = {'ev': 'match.created'} if host else {'re': join_seq, 'code': 'ok'}
            self.event(side, json.dumps({**head, 'match': self.match, 'session': self.match,
                                         'role': 'host' if host else 'join', 'guest': 'tu023',
                                         'build': 3, 'peer': {'player': other, 'name': other}}, separators=(',', ':')))
            self.event(side, json.dumps({'ev': 'match.peer', 'match': self.match, 'player': other, 'name': other,
                                         'role': 'join' if host else 'host', 'ip': '127.0.0.1',
                                         'port': side.port['bridge']}, separators=(',', ':')))

    def run(self):
        while not self.stopping.is_set():
            for side in self.sides:
                self.serve(side)
            for sock in select.select(list(self.sockets), [], [], 0.002)[0]:
                side, kind = self.sockets[sock]
                try:
                    data = sock.recv(65536)
                except OSError:
                    continue
                if len(self.sides) < 2:
                    continue
                other = self.sides[1] if side is self.sides[0] else self.sides[0]
                out = next(s for s, (owner, k) in self.sockets.items() if owner is other and k == kind)
                port = other.port['game' if kind == 'control' else 'ggpo']
                late = self.delay + random.random() * self.jitter if kind == 'ggpo' else 0
                self.queue.append((time.time() + late, len(self.queue), out, data, port))
                self.datagrams[kind] += 1
            now = time.time()
            due = sorted((q for q in self.queue if q[0] <= now), key=lambda q: (q[0], q[1]))
            self.queue = [q for q in self.queue if q[0] > now]
            for _, _, out, data, port in due:
                try:
                    out.sendto(data, ('127.0.0.1', port))
                except OSError:
                    pass

    def close(self):
        self.stopping.set()
        self.join(5)
        for sock in self.sockets:
            sock.close()


def wait_for(ready, seconds, what, sides=()):
    end = time.time() + seconds
    while time.time() < end:
        for side in sides:
            side.tick()
        if ready():
            return
        time.sleep(0.05)
    raise Failure(f'timeout: {what}')


# ---- commands ---------------------------------------------------------------------------------------------------

def check_game_files(game_data):
    for name, expected in GAME_FILES.items():
        path = Path(game_data) / name
        if not path.is_file():
            raise Failure(f'{path} is missing: install the base game and the Title Update with the launcher')
        if sha256(path) != expected:
            raise Failure(f'{path} is not the supported file')


def binary_facts(exe):
    exe = Path(exe).resolve()
    if not exe.is_file():
        raise Failure(f'game binary not found: {exe}')
    runtime = exe.parent / ('rexruntime.dll' if exe.suffix == '.exe' else 'librexruntime.so')
    plugin = runtime.with_name('rexgpu-xenos.dll' if exe.suffix == '.exe' else 'librexgpu-xenos.so')
    if not runtime.is_file() or not plugin.is_file():
        raise Failure(f'runtime libraries missing next to {exe}')
    return {'exe': sha256(exe), 'runtime': sha256(runtime), 'gpu_plugin': sha256(plugin)}


def packaged_facts(path, exe, bridge):
    """build-facts.json stands in for the sources and the CMake cache; the binaries must still be the ones it names."""
    try:
        facts = json.loads(Path(path).read_text(encoding='utf-8'))
    except (OSError, ValueError):
        raise Failure(f'cannot read {path}') from None
    found = binary_facts(exe)
    if bridge:
        found['bridge'] = sha256(bridge)
        library = Path(bridge).resolve().parent / facts.get('eos_library_name', '')
        found['eos_library'] = sha256(library) if library.is_file() else None
    for key, value in found.items():
        if facts.get(key) != value:
            raise Failure(f'{key} does not match build-facts.json: wrong or damaged file')
    if facts.get('ggpo_commit') != GGPO_COMMIT or facts.get('ggpo_version') != '1.0.0':
        raise Failure('build-facts.json does not name GGPO-Next v1.0.0')
    if facts.get('runner') != tree_hash([('runner', Path(__file__).resolve())]):
        raise Failure('this script is not the one the folder was packaged with')
    return {k: facts[k] for k in ('exe', 'runtime', 'gpu_plugin', 'game_revision', 'bridge_revision', 'runner',
                                  'ggpo_commit', 'ggpo_version')}


def local_facts(args, need_revisions=False):
    check_game_files(args.game_data)
    platform = 'windows' if WINDOWS else sys.platform
    if getattr(args, 'facts', None):
        facts = packaged_facts(args.facts, args.exe, getattr(args, 'bridge', None))
    else:
        exe = Path(args.exe).resolve()
        facts = {**binary_facts(exe), **build_facts(args.build_dir or exe.parent, args.ggpo_source, args.git)}
        if need_revisions:
            facts.update(revisions(ROOT, args.generated))
    if args.expect_exe_sha and not facts['exe'].startswith(args.expect_exe_sha.lower()):
        raise Failure(f'game binary is {facts["exe"][:16]}…, expected {args.expect_exe_sha}')
    return {'platform': platform, **facts}


def command_facts(args):
    exe, bridge = Path(args.exe).resolve(), Path(args.bridge).resolve()
    library = bridge.parent / args.eos_library
    if not bridge.is_file() or not library.is_file():
        raise Failure('bridge or EOS library not found')
    facts = {**binary_facts(exe), **build_facts(args.build_dir or exe.parent, args.ggpo_source, args.git),
             **revisions(Path(args.root).resolve(), args.generated), 'bridge': sha256(bridge),
             'eos_library_name': args.eos_library, 'eos_library': sha256(library)}
    Path(args.out).write_text(json.dumps(facts, indent=1), encoding='utf-8')
    print(json.dumps(facts, indent=1))
    return 0


def command_run(args):
    path = args.config or os.environ.get('SSF2T_EOS_CONFIG')
    if args.facts and path and Path(args.facts).resolve().parent in Path(path).resolve().parents:
        raise Failure('keep the EOS config (credentials) outside the portable folder')
    config = load_config(args.config, args.role, args.dev_auth)
    code = args.pair_code or os.environ.get('SSF2T_PAIR_CODE')
    if args.role == 'host' and not code:
        code = secrets.token_hex(6)
        say(f'código de pareamento (use o mesmo no convidado): {code}')
    if not code or len(code) < 8:
        raise Failure('pass --pair-code (or SSF2T_PAIR_CODE), at least 8 characters')
    bridge = Path(args.bridge).resolve()
    if not bridge.is_file():
        raise Failure(f'EOS bridge not found: {bridge}')
    if subprocess.run([str(bridge), '--self-test'], cwd=bridge.parent, capture_output=True, timeout=60).returncode:
        raise Failure('EOS bridge --self-test failed')
    say('conferindo binários, arquivos do jogo e revisão')
    facts = {**local_facts(args, need_revisions=True), 'bridge': sha256(bridge), 'role': args.role}
    side = Side(args.out, args.role)
    (side.out / 'facts.json').write_text(json.dumps(facts, indent=1))
    pair = markers = None
    try:
        pair = open_pair(args.role, args.listen, args.connect, code)
        pair.send(type='facts', facts=facts)
        other = pair.wait('facts', 120)['facts']
        (side.out / 'peer-facts.json').write_text(json.dumps(other, indent=1))
        if other.get('role') == args.role:
            raise Failure('both PCs have the same role')
        for key in ('game_revision', 'bridge_revision', 'runner', 'ggpo_commit', 'ggpo_version'):
            if facts[key] != other.get(key):
                raise Failure(f'the two PCs differ in {key}: {facts[key]} / {other.get(key)}')
        say(f'mesma revisão {facts["game_revision"][:16]} e GGPO-Next {facts["ggpo_version"]}; binários: '
            f'{facts["platform"]} {facts["exe"][:16]}, {other["platform"]} {other["exe"][:16]}')

        bucket = 'SSF2T' + hmac.new(pair.key, b'bucket', 'sha256').hexdigest()[:24]
        markers = Markers(side.eos, side.peer, pair)
        side.start_bridge(bridge, config, args.route, bucket)
        puid = None
        end = time.time() + 150
        while not (side.eos / 'menu-auth-ready').exists():
            side.check_bridge()
            markers.sync()
            if time.time() > end:
                raise Failure('EOS login/rendezvous timed out')
            try:
                puid = puid or (side.eos / 'puid').read_text().strip() or None
            except OSError:
                pass
            time.sleep(0.05)
        markers.sync()
        puid = puid or (side.eos / 'puid').read_text().strip()
        lines = side.bridge_log()
        login = {'auth': 'auth_login=ok' in lines, 'connect': 'connect_login=ok' in lines,
                 'puid_fingerprint': hashlib.sha256(puid.encode()).hexdigest()[:12]}
        pair.send(type='login', **login)
        theirs = pair.wait('login', 150, markers.sync)
        say(f'login local auth={login["auth"]} connect={login["connect"]} puid#{login["puid_fingerprint"]}; '
            f'par auth={theirs["auth"]} connect={theirs["connect"]} puid#{theirs["puid_fingerprint"]}')
        if not all((login['auth'], login['connect'], theirs['auth'], theirs['connect'])):
            raise Failure('Auth/Connect login not confirmed on both PCs')
        if login['puid_fingerprint'] == theirs['puid_fingerprint']:
            raise Failure('both PCs have the same Product User Id')
        facts['login'], facts['peer_login'] = login, {k: theirs[k] for k in login}
        (side.out / 'facts.json').write_text(json.dumps(facts, indent=1))

        side.start_game(args.exe, args.game_data)
        say('jogo iniciado. Menu: Multiplayer > Online. ' +
            ('Crie a partida (Create Match) e espere o convidado.' if args.role == 'host'
             else 'Depois que o anfitrião criar, use Find Match e entre.') +
            ' Jogue até a tela de Results e não feche o jogo antes do veredito.')
        end = time.time() + args.timeout
        announced = False
        while not side.finished():
            side.check_bridge()
            side.tick()
            markers.sync()
            if side.synchronized and not announced:
                announced = True
                say('luta GGPO sincronizada; coletando checksums')
            if side.desync and side.closed is not None:
                break
            if time.time() > end:
                raise Failure(f'no finished fight within {args.timeout} s')
            time.sleep(0.03)
        mine = side.summary()
        (side.out / 'summary.json').write_text(json.dumps(mine, indent=1))
        pair.send(type='summary', summary=mine)
        theirs = pair.wait('summary', 180, markers.sync)['summary']
        (side.out / 'peer-summary.json').write_text(json.dumps(theirs, indent=1))
        result = compare(mine, theirs)
        if args.route not in mine['route'] or len(mine['route']) != 1:
            result['problems'].append(f'rota observada {mine["route"]}, esperada {args.route}')
            result['verdict'] = 'REPROVADO'
        text = report(result, mine, theirs)
        (side.out / 'result.json').write_text(json.dumps(result, indent=1))
        (side.out / 'resultado.txt').write_text(text + '\n', encoding='utf-8')
        print(text, flush=True)
        say(f'feche o jogo quando quiser (encerro sozinho em {args.hold} s)')
        end = time.time() + args.hold
        while time.time() < end and side.game.poll() is None:
            time.sleep(0.2)
        return 0 if result['verdict'] == 'APROVADO' else 2
    finally:
        # The guest leaves the lobby while the host's still exists.
        try:
            if args.role == 'host' and pair:
                pair.wait('left', 20)
        except (Failure, OSError):
            pass
        side.stop_bridge()
        try:
            if args.role == 'guest' and pair:
                pair.send(type='left')
        except (Failure, OSError):
            pass
        side.stop_game()
        if leaks := leaked_fields(side.out, config):
            say(f'ATENÇÃO: valores da configuração EOS apareceram em arquivos: {leaks}. Não compartilhe a pasta.')
        else:
            say('nenhum valor da configuração EOS nos arquivos de resultado')
        say(f'evidências em {side.out}')


def process_env_names(process):
    try:
        data = Path(f'/proc/{process.pid}/environ').read_bytes()
    except OSError:
        return None
    return sorted(item.split(b'=', 1)[0].decode() for item in data.split(b'\0') if item.startswith(b'SSF2T_'))


def command_validate(args):
    facts = local_facts(args)
    say(f'binário {facts["exe"]} | GGPO-Next {facts["ggpo_version"]} {facts["ggpo_commit"][:8]}')
    side = Side(args.out, args.role)
    fake = FakeBridge([side])
    try:
        fake.start()
        side.start_game(args.exe, args.game_data)
        wait_for(lambda: args.role in fake.hello, 90, 'the game never sent hello to the bridge mailbox', [side])
        wait_for(lambda: side.found(f'Game executable: version {TU_VERSION}'), 30, 'TU version line', [side])
        time.sleep(5)
        side.read_log()
        names = process_env_names(side.game)
        checks = [
            ('caixa de mensagens: hello do jogo, sem identidade (só op e seq)', fake.hello[args.role] == ['op', 'seq']),
            ('log: jogo entrou no serviço da ponte (porta e canal aceitos)', side.found('online signed in')),
            ('log: imagem tu023', side.found('guest=tu023')),
            (f'log: Game executable {TU_VERSION}', True),
            ('log: canal online conectado', side.found('online worker connected')),
            ('log: sem erro de porta, cvar ou protocolo', not any(
                re.search(r'socket bind failed|malformed server message|[Uu]nknown (cvar|flag|option)|versions differ', line)
                for line in side.lines)),
        ]
        if names is not None:
            expected = sorted(k for k in side.game_env() if k.startswith('SSF2T_'))
            checks.append(('ambiente do jogo: só as variáveis esperadas, nenhuma de identidade EOS', names == expected))
        for name, ok in checks:
            say(f'{"OK  " if ok else "FALHA"} {name}')
        say(f'argumentos: {" ".join(a.split("=")[0] for a in side.game_args(args.game_data))}')
        return 0 if all(ok for _, ok in checks) else 1
    finally:
        side.stop_game()
        fake.close()


def command_rehearse(args):
    facts = local_facts(args)
    say(f'ensaio local (SEM EOS) com o binário {facts["exe"][:16]}')
    base = Path(args.out).resolve()
    sides = [Side(base / 'host', 'host'), Side(base / 'guest', 'guest')]
    host, guest = sides
    fake = FakeBridge(sides, args.delay_ms, args.jitter_ms)
    code, channels, errors = secrets.token_hex(8), {}, []
    port = free_udp_ports(1)[0]

    def join(role):
        try:
            channels[role] = open_pair(role, f'127.0.0.1:{port}', f'127.0.0.1:{port}', code)
        except Exception as error:
            errors.append(error)

    threads = [threading.Thread(target=join, args=(r,), daemon=True) for r in ('host', 'guest')]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join(60)
    if errors or len(channels) != 2:
        raise Failure(f'pair channel failed: {errors}')
    markers = [Markers(s.eos, s.peer, channels[s.role]) for s in sides]
    sequence = [0]

    def pads(buttons, who=sides):
        sequence[0] += 1
        for side in who:
            write_atomic(side.out / 'menu.txt', f'{sequence[0]} {buttons}\n')

    def tick():
        for side in sides:
            side.tick()
        for marker in markers:
            marker.sync()

    def pause(seconds):
        end = time.time() + seconds
        while time.time() < end:
            tick()
            time.sleep(0.02)

    def press(buttons, after=0.65, who=sides):
        pads(buttons, who)
        pause(0.18)
        pads('0 0', who)
        pause(after)

    def until(pattern, seconds, who=sides):
        end = time.time() + seconds
        while not all(any(re.search(pattern, line) for line in s.lines) for s in who):
            if time.time() > end:
                raise Failure(f'timeout waiting for {pattern!r}')
            tick()
            time.sleep(0.02)

    try:
        # Rendezvous markers travel the pair channel as in a real match.
        for side in sides:
            write_atomic(side.eos / 'puid', secrets.token_hex(16) + '\n')
            write_atomic(side.eos / f'{fake.match}-listening', '1\n')
        pads('0 0')
        fake.start()
        for side in sides:
            side.start_game(args.exe, args.game_data, {'SSF2T_EOS_MENU_PAD': str(side.out / 'menu.txt')})
        until('skip intro: startup presentation bypassed guest=tu023', 90)
        pause(3)
        press('10 0', 1.2)
        press('2 0')
        press('1000 0')
        until('multiplayer menu enter guest=tu023', 15)
        press('2 0')
        press('1000 0', 1.2)
        press('2 0', who=[host])  # Create Match is third: Find Match, Custom Match, Create Match
        press('2 0', who=[host])
        press('1000 0', 0.85, [host])
        press('2 0', who=[host])
        press('8 0', who=[host])  # infinite timer, so Results follows a KO
        press('2 0', who=[host])
        press('4 0', who=[host])  # one round
        press('1000 0', 7, [host])
        press('1000 0', 1, [guest])
        until('GameLobby players value=2', 50)
        press('1000 0', 2.5, [host])
        press('2 0', who=[guest])
        press('1000 0', 7.5)
        until('EOS GGPO fight synchronized', 40)
        say('luta sincronizada; atacando até o KO')
        deadline, i = time.time() + args.fight_timeout, 0
        while host.closed is None and time.time() < deadline:
            pads('8 0', [host])
            if i % 7 == 3:
                press(('4000 0', '4 0', '8000 0')[i % 3], 0, [guest])
            pause(0.25)
            press('4008 0' if i % 2 else '8008 0', 0, [host])
            i += 1
        pads('0 0')
        end = time.time() + 60
        while not all(s.finished() for s in sides):
            if time.time() > end:
                raise Failure(f'fight did not close on both: host={host.closed} guest={guest.closed}')
            pause(0.2)
        a, b = (s.summary() for s in sides)
        for s, summary in zip(sides, (a, b)):
            (s.out / 'summary.json').write_text(json.dumps(summary, indent=1))
        channels['guest'].send(type='summary', summary=b)
        b = channels['host'].wait('summary', 30)['summary']
        a['route'] = b['route'] = ['(ensaio local)']
        result = compare(a, b)
        text = 'ENSAIO LOCAL, SEM EOS\n' + report(result, a, b) + f'\ndatagramas repassados: {fake.datagrams}'
        (base / 'result.json').write_text(json.dumps(result, indent=1))
        (base / 'resultado.txt').write_text(text + '\n', encoding='utf-8')
        print(text, flush=True)
        return 0 if result['verdict'] == 'APROVADO' else 2
    finally:
        for side in sides:
            side.stop_game()
        fake.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    for name in ('run', 'validate', 'rehearse'):
        p = commands.add_parser(name)
        p.add_argument('--exe', required=True, help='game binary, next to its runtime library')
        p.add_argument('--game-data', required=True, help='extracted game files (--game_data_root)')
        p.add_argument('--out', required=True, help='new directory for logs and evidence')
        p.add_argument('--build-dir', help='CMake build directory (default: the folder of --exe)')
        p.add_argument('--ggpo-source', help='GGPO-Next checkout the library was built from')
        p.add_argument('--git', default='git')
        p.add_argument('--expect-exe-sha', help='refuse to run another game binary (SHA-256 or prefix)')
        if name != 'rehearse':
            p.add_argument('--facts', help='build-facts.json of a portable folder (instead of sources and CMake cache)')
        if name != 'rehearse':
            p.add_argument('--role', choices=('host', 'guest'), required=name == 'run', default='host')
        if name == 'run':
            p.add_argument('--bridge', required=True, help='eos-p2p-bridge executable, next to the EOS library')
            p.add_argument('--config', help='local EOS JSON (or SSF2T_EOS_CONFIG)')
            p.add_argument('--dev-auth', help='Dev Auth Tool host:port (or SSF2T_EOS_DEV_AUTH_ADDRESS)')
            p.add_argument('--listen', help='host: [IP:]PORT of the pairing channel (TCP)')
            p.add_argument('--connect', help='guest: HOST_IP:PORT of the pairing channel')
            p.add_argument('--pair-code', help='shared code (or SSF2T_PAIR_CODE); the host makes one if omitted')
            p.add_argument('--route', choices=('direct', 'relay'), default='direct')
            p.add_argument('--generated', help='generated code directory with base/ and tu/')
            p.add_argument('--timeout', type=int, default=900, help='seconds from game start to a finished fight')
            p.add_argument('--hold', type=int, default=120, help='seconds to leave the game open after the verdict')
        if name == 'rehearse':
            p.add_argument('--delay-ms', type=int, default=50, help='one-way GGPO delay, to force rollbacks')
            p.add_argument('--jitter-ms', type=int, default=20)
            p.add_argument('--fight-timeout', type=int, default=180)
    p = commands.add_parser('facts')
    p.add_argument('--exe', required=True)
    p.add_argument('--bridge', required=True)
    p.add_argument('--eos-library', required=True, help='EOS library file name next to the bridge')
    p.add_argument('--build-dir', required=True)
    p.add_argument('--ggpo-source', required=True)
    p.add_argument('--git', default='git')
    p.add_argument('--root', required=True, help='source tree this build was compiled from')
    p.add_argument('--generated')
    p.add_argument('--out', required=True)
    p = commands.add_parser('manifest')
    p.add_argument('--generated')
    p.add_argument('--root', default=str(ROOT))
    p = commands.add_parser('compare')
    p.add_argument('a')
    p.add_argument('b')
    args = parser.parse_args()
    try:
        if args.command == 'facts':
            return command_facts(args)
        if args.command == 'manifest':
            print(json.dumps(revisions(Path(args.root).resolve(), args.generated), indent=1))
            return 0
        if args.command == 'compare':
            a, b = (json.loads(Path(p).read_text()) for p in (args.a, args.b))
            result = compare(a, b)
            print(report(result, a, b))
            return 0 if result['verdict'] == 'APROVADO' else 2
        return {'run': command_run, 'validate': command_validate, 'rehearse': command_rehearse}[args.command](args)
    except Failure as error:
        say(f'FALHA: {error}')
        return 1
    except KeyboardInterrupt:
        say('interrompido')
        return 130


if __name__ == '__main__':
    sys.exit(main())
