#!/usr/bin/env python3
"""Play online: starts the EOS bridge and the game, like a normal online match. Same file on Windows and Linux.

No pairing code, IP address, port forwarding, Dev Auth Tool or SSH. The lobby is found through EOS and the route
is direct when the NATs allow it, relay otherwise. In the game:
Multiplayer > Online, then Create Match on one PC and Find Match on the other.

Needs only the local EOS JSON (ProductId, SandboxId, DeploymentId, ClientId, ClientSecret), kept outside the game
folder. The launcher provides the values privately to the EOS bridge through its process environment.
Windows defaults to Epic account login and runs the bridge in the bootstrapped game for the Social Overlay.
Both PCs must have the same game revision: it is part of the lobby bucket, so other builds are simply not found."""
import argparse
import hashlib
import importlib.util
import json
import os
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location('casual', HERE / 'eos-casual-direct.py')
casual = importlib.util.module_from_spec(spec)
spec.loader.exec_module(casual)
say = casual.say
STATS = os.environ.get('SSF2T_STATS') != '0'  # SSF2T_STATS=0 turns the pacing measurements off


class OnlineSide(casual.Side):
    def __init__(self, out, profile):
        super().__init__(out, 'guest')  # in an open lobby the game's menu decides who hosts
        self.profile = Path(profile).resolve()
        self.profile.mkdir(parents=True, exist_ok=True)

    def bridge_env(self, config, route):
        """Ranked is part of the product: Epic stats and leaderboard, the player's own ledger kept with the profile."""
        env = self.login_env(config, route)
        env.update({'SSF2T_EOS_RANKED': '1', 'SSF2T_EOS_RANKED_UI': '1',
                    'SSF2T_EOS_RANKED_LEDGER': str(self.profile / 'ranked-ledger.txt')})
        return env

    def login_env(self, config, route):
        scopes = os.environ.get('SSF2T_EOS_SCOPES', '')
        # Friends management is reserved for Epic first-party products.
        if 'manage' in scopes:
            scopes = 'friends,presence,country'
        if os.environ.get('SSF2T_LOGIN') == 'epic':  # the player's own Epic account: persistent sign-in, else the Account Portal
            env = super().bridge_env({**config, 'address': '', 'credential': ''}, route)
            del env['SSF2T_EOS_DEV_AUTH_ADDRESS'], env['SSF2T_EOS_DEV_AUTH_CREDENTIAL']
            env.update({'SSF2T_EOS_LOGIN': 'epic', 'SSF2T_EOS_OPEN': '1', 'SSF2T_EOS_PROVISION_MISSING_USERS': '1',
                        'SSF2T_EOS_SCOPES': scopes})
            return env
        if os.environ.get('SSF2T_LOGIN') == 'devauth':  # development: Epic account through the Dev Auth Tool (Dev only)
            env = super().bridge_env({**config, 'address': os.environ['SSF2T_EOS_DEV_AUTH_ADDRESS'],
                                      'credential': os.environ['SSF2T_EOS_DEV_AUTH_CREDENTIAL']}, route)
            env.update({'SSF2T_EOS_OPEN': '1', 'SSF2T_EOS_PROVISION_MISSING_USERS': '1',
                        'SSF2T_EOS_SCOPES': scopes})
            if not STATS:
                env['SSF2T_EOS_STATS'] = '0'
            return env
        env = super().bridge_env({**config, 'address': '', 'credential': ''}, route)
        del env['SSF2T_EOS_DEV_AUTH_ADDRESS'], env['SSF2T_EOS_DEV_AUTH_CREDENTIAL']
        env.update({'SSF2T_EOS_LOGIN': 'deviceid', 'SSF2T_EOS_OPEN': '1',
                    'SSF2T_EOS_PROVISION_MISSING_USERS': '1'})  # first run on a PC creates its EOS player
        if not STATS:
            env['SSF2T_EOS_STATS'] = '0'
        return env

    def start_desktop_game(self, bootstrapper, game_data, config, route, bucket, extra=None):
        env = self.game_env(extra)
        env.update(self.bridge_env(config, route))
        env.update(SSF2T_EOS_NATIVE_BRIDGE='1', SSF2T_EOS_NATIVE_BUCKET=bucket,
                   SSF2T_EOS_NATIVE_PORT=str(self.port['bridge']), SSF2T_EOS_NATIVE_PEER=str(self.peer))
        self.shm_before = casual.shm_files()
        self.game = subprocess.Popen([str(bootstrapper), *self.game_args(game_data)], cwd=bootstrapper.parent,
                                     env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                     stderr=subprocess.DEVNULL)

    def game_env(self, extra=None):
        env = super().game_env(extra)
        env['SSF2T_EOS_RANKED_UI'] = '1'  # the game's menus choose Ranked or Player Match
        env['SSF2T_EOS_TOURNAMENT_UI'] = '1'
        del env['SSF2T_EOS_RANKED_TRACE']  # no test instrumentation while playing
        if STATS:  # one pacing report per session, kept in memory and written when each fight closes
            env.setdefault('SSF2T_FRAME_STATS', str(self.out / 'frame-stats.csv'))
        else:
            env.pop('SSF2T_FRAME_STATS', None)
        return env


def config_values(path, remember):
    if not path and remember.is_file():
        path = remember.read_text(encoding='utf-8').strip()
    if not path or not Path(path).is_file():
        path = input('Caminho do JSON EOS, FORA desta pasta (pode arrastar o arquivo): ').strip().strip('"\'')
    try:
        data = json.loads(Path(path).read_text(encoding='utf-8-sig'))
    except (OSError, ValueError):
        raise casual.Failure('o arquivo de configuracao EOS nao existe ou nao e um JSON valido') from None
    for name in casual.CONFIG_FIELDS:
        if not isinstance(data.get(name), str) or not data[name].strip():
            raise casual.Failure(f'configuracao EOS: campo {name} vazio ou ausente')
    remember.write_text(str(Path(path).resolve()), encoding='utf-8')  # only the path is remembered
    return {name: data[name] for name in casual.CONFIG_FIELDS}


def desktop_bootstrapper(exe):
    bootstrapper = exe.parent / 'EOSBootstrapper.exe'
    files = (bootstrapper, bootstrapper.with_suffix('.ini'), exe.parent / 'eos/ssf2t-eos-bridge.dll',
             exe.parent / 'eos/EOSSDK-Win64-Shipping.dll')
    return bootstrapper if all(path.is_file() for path in files) else None


def install_desktop_runtime(bootstrapper, config_file, config, home):
    service = (Path(os.environ['ProgramFiles(x86)']) /
               'Epic Games/Epic Online Services/service/EpicOnlineServicesHost.exe')
    marker = home / 'eos-runtime-installed.txt'
    fingerprint = hashlib.sha256(config['ProductId'].encode('ascii')).hexdigest()
    if service.is_file() and marker.is_file() and marker.read_text(encoding='ascii').strip() == fingerprint:
        return
    installer = HERE / 'prepare-eos-runtime.ps1'
    result = subprocess.run(['powershell.exe', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(installer),
                             '-Destination', str(bootstrapper.parent), '-EosConfig', str(config_file)])
    if result.returncode == 3010:
        raise casual.Failure('reinicie o Windows para concluir a instalação do Epic Online Services')
    if result.returncode != 0 or not service.is_file():
        raise casual.Failure('o redistribuível oficial do Epic Online Services não foi instalado')
    casual.write_atomic(marker, fingerprint + '\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ('exe', 'game-data', 'bridge', 'facts', 'home'):
        parser.add_argument('--' + name, required=True)
    parser.add_argument('--legacy-bridge', action='store_true', help='Use the external EOS bridge on Windows')
    parser.add_argument('--config', help='local EOS JSON; remembered after the first run')
    parser.add_argument('--route', choices=('auto', 'relay', 'direct'), default='auto',
                        help='auto (normal), or force relay/direct to compare them; use the same on both PCs')
    args = parser.parse_args()
    if os.name == 'nt':
        os.environ.setdefault('SSF2T_LOGIN', 'epic')
    home, bridge, exe = Path(args.home).resolve(), Path(args.bridge).resolve(), Path(args.exe).resolve()
    side = None
    try:
        home.mkdir(parents=True, exist_ok=True)
        config_file = home / 'eos-config-path.txt'
        config = config_values(args.config, config_file)
        revision = json.loads(Path(args.facts).read_text(encoding='utf-8'))['game_revision']
        side = OnlineSide(home / 'logs' / time.strftime('%Y%m%d-%H%M%S'), home / 'profile')
        say(f'revisao do jogo {revision[:16]}; conectando ao EOS' + (f' (rota forcada: {args.route})' if args.route != 'auto' else ''))
        bucket = 'SSF2T' + revision[:20]
        use_desktop = os.name == 'nt' and os.environ.get('SSF2T_LOGIN') == 'epic' and not args.legacy_bridge
        desktop = desktop_bootstrapper(exe) if use_desktop else None
        if desktop:
            install_desktop_runtime(desktop, Path(config_file.read_text(encoding='utf-8').strip()), config, home)
            side.start_desktop_game(desktop, args.game_data, config, args.route, bucket)
        else:
            side.start_bridge(bridge, config, args.route, bucket)
        end = time.monotonic() + (300 if desktop else 90)
        while not (side.eos / 'menu-auth-ready').exists():
            if desktop:
                if side.game.poll() is not None:
                    raise casual.Failure('o jogo foi fechado durante a inicialização do EOS')
                errors = [line for line in side.bridge_log() if line.startswith('error=')]
                if errors:
                    raise casual.Failure(f'falha no EOS ({errors[-1]})')
            else:
                side.check_bridge()
            if time.monotonic() > end:
                raise casual.Failure('o login no EOS não respondeu')
            time.sleep(0.05)
        if not desktop:
            side.start_game(exe, args.game_data)
        say('jogo aberto. Multiplayer > Online: num PC, Create Match; no outro, Find Match.')
        seen, warned = 0, False
        while side.game.poll() is None:
            lines = side.bridge_log()
            for line in lines[seen:]:
                if line.startswith(('route=', 'menu_lobby=', 'menu_search=', 'error=')):
                    say('ponte: ' + line)
            seen = len(lines)
            if side.bridge and side.bridge.poll() is not None and not warned:
                warned = True
                say('a ponte EOS parou; feche o jogo e abra de novo para jogar online')
            time.sleep(0.2)
        side.read_log()
        for line in side.lines:
            if 'EOS GGPO fight closed' in line or 'EOS GGPO desync' in line:
                say(line.split('EOS GGPO ', 1)[1])
        return 0
    except casual.Failure as error:
        say(f'FALHA: {error}')
        return 2
    finally:
        if side:
            if side.bridge:
                side.stop_bridge()
                side.stop_game()
            elif side.game and side.game.poll() is None:
                # The bootstrapper owns its child. Signal the in-process service and let the player close the window.
                (side.eos / 'stop').touch()
            for line in side.bridge_log():
                if line.startswith(('menu_loop ', 'menu_ggpo_')):
                    say('ponte: ' + line)
            say(f'registros em {side.out}')


if __name__ == '__main__':
    sys.exit(main())
