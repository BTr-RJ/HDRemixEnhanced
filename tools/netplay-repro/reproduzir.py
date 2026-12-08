"""Directed repro on one PC: two local games (the rehearse harness: stand-in bridge, delayed GGPO, no EOS).

The host fills the super gauge with fireballs and fires supers; the guest keeps tapping crouch / crouch-block. So the host rolls back and
replays all the time while the guest runs straight through: replay against normal execution, same frame, same inputs.
Both write full state traces. Stops at the first desync, or 6 s after the host replayed active trail objects.
Regression test, exit code: 0 trail replayed and states agree, 1 desync, 2 inconclusive (no super came out).

Usage: python reproduzir.py <package folder> <new result folder> [seconds of fight]"""
import importlib.util
import os
import secrets
import subprocess
import sys
import threading
import time
from pathlib import Path

package, base = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
seconds = int(sys.argv[3]) if len(sys.argv) > 3 else 150
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location('casual', package / 'tools' / 'eos-casual-direct.py')
casual = importlib.util.module_from_spec(spec)
spec.loader.exec_module(casual)

# pad bits: 1 up, 2 down, 4 left, 8 right, 1000 A, 2000 B, 4000 X, 8000 Y, 100 LB. The host's fighter faces right.
FIREBALL = ('2', 'a', '8', '4008')
SUPER = ('2', 'a', '8', '2', 'a', '8', '4008')  # two quarter circles + punch
MOVES = {**{f'fireball{i}': FIREBALL for i in range(6)}, 'super': SUPER}

sides = [casual.Side(base / 'host', 'host'), casual.Side(base / 'guest', 'guest')]
host, guest = sides
fake = casual.FakeBridge(sides, delay_ms=70, jitter_ms=20)
checked = set()
channels, port, code = {}, casual.free_udp_ports(1)[0], secrets.token_hex(8)


def join(role):
    channels[role] = casual.open_pair(role, f'127.0.0.1:{port}', f'127.0.0.1:{port}', code)


threads = [threading.Thread(target=join, args=(r,), daemon=True) for r in ('host', 'guest')]
for thread in threads:
    thread.start()
for thread in threads:
    thread.join(60)
markers = [casual.Markers(s.eos, s.peer, channels[s.role]) for s in sides]
sequence = [0]


def pads(buttons, who):
    sequence[0] += 1
    for side in who:
        casual.write_atomic(side.out / 'menu.txt', f'{sequence[0]} {buttons}\n')


def trail_replayed():
    """Replayed frames on the host whose state has an active 8F trail object (record 065E0, or 06760 for side 2)."""
    path = host.eos / 'ranked-fight-1.txt'
    if not path.exists():
        return 0
    lines = path.read_text(errors='replace').splitlines()
    size = next((int(l.split()[1]) for l in lines if l.startswith('bytes')), 0)
    frames = sorted({int(p[1]) for p in (l.split() for l in lines) if len(p) > 4 and p[0] == 'apply' and p[4] != '0'})
    count = 0
    with open(path.with_suffix('.bin'), 'rb') as stream:
        for frame in frames:
            if frame in checked:
                continue
            checked.add(frame)
            for at in (0x65E0, 0x6760):
                stream.seek(frame * size + at)
                record = stream.read(0x24)
                if len(record) == 0x24 and record[:2] == b'\x01\x01' and record[0x20] == 0x8F and record[0x22] == 0x0E:
                    count += 1
                    break
    return count


def tick():
    for side in sides:
        side.read_log()
        if side.game and side.game.poll() is not None:
            raise casual.Failure(f'the {side.role} game exited rc={side.game.returncode}; see {side.log}')
    for marker in markers:
        marker.sync()


def pause(duration):
    end = time.time() + duration
    while time.time() < end:
        tick()
        time.sleep(0.01)


def press(buttons, after=0.65, who=sides):
    pads(buttons, who)
    pause(0.18)
    pads('0 0', who)
    pause(after)


def until(text, limit):
    end = time.time() + limit
    while not all(s.found(text) for s in sides):
        if time.time() > end:
            raise casual.Failure(f'timeout waiting for {text!r}')
        tick()
        time.sleep(0.02)


try:
    for side in sides:
        casual.write_atomic(side.eos / 'puid', secrets.token_hex(16) + '\n')
        casual.write_atomic(side.eos / f'{fake.match}-listening', '1\n')
    pads('0 0', sides)
    fake.start()
    for side in sides:
        side.start_game(package / 'ssf2t_hd_remix.exe', package / 'game',
                        {'SSF2T_EOS_MENU_PAD': str(side.out / 'menu.txt'), 'SSF2T_EOS_RANKED_TRACE': '1'})
    # the same menu walk as command_rehearse
    until('skip intro: startup presentation bypassed guest=tu023', 120)
    pause(3)
    press('10 0', 1.2)
    press('2 0')
    press('1000 0')
    end = time.time() + 20
    while not all(s.found('multiplayer menu enter guest=tu023') for s in sides):
        if time.time() > end:
            raise casual.Failure('multiplayer menu not reached')
        pause(0.1)
    press('2 0')
    press('1000 0', 1.2)
    if host.found('find=1 custom=1'):  # builds with Custom Match: Create Match is the third row
        press('2 0', who=[host])
    press('1000 0', 0.85, [host])
    press('2 0', who=[host])
    press('8 0', who=[host])  # infinite timer
    press('2 0', who=[host])
    press('1000 0', 7, [host])
    press('1000 0', 1, [guest])
    end = time.time() + 50
    while not all(any('GameLobby players value=2' in line for line in s.lines) for s in sides):
        if time.time() > end:
            raise casual.Failure('lobby did not fill')
        pause(0.1)
    press('1000 0', 2.5, [host])
    press('2 0', who=[guest])
    press('1000 0', 7.5)
    until('EOS GGPO fight synchronized', 60)
    casual.say('luta sincronizada; golpes no host, toques no convidado')
    if os.environ.get('REPRO_WATCH'):  # arena offsets: hardware watchpoint on the host (vigiar.py)
        subprocess.Popen([sys.executable, '-I', str(Path(__file__).with_name('vigiar.py')), str(host.game.pid),
                          str(seconds + 5), str(base / 'escritores.txt'), *os.environ['REPRO_WATCH'].split()])

    names, started, step, crouch = list(MOVES), time.time(), 0, 0

    def churn(duration):  # the guest's crouch / crouch-block taps: every change makes the host roll back
        global crouch
        end = time.time() + duration
        while time.time() < end:
            crouch ^= 1
            pads('2 0' if crouch else 'a 0', [guest])
            pause(0.07)

    churn(9)  # round intro
    covered, seen_at = 0, None
    while time.time() - started < seconds and not (host.desync or guest.desync):
        covered += trail_replayed()
        if covered and seen_at is None:
            seen_at = time.time()
            casual.say('rastro ativo refeito no host')
        if seen_at and time.time() - seen_at > 6:
            break
        name = names[step % len(names)]
        for buttons in MOVES[name]:
            pads(f'{buttons} 0', [host])
            pause(0.05)
        pads('0 0', [host])
        casual.say(f'golpe {step}: {name}')
        churn(1.6)
        step += 1
        if any(s.closed for s in sides):
            break
    pause(2)
    for side in sides:
        casual.say(f'{side.role}: desync={side.desync} fechamento={side.closed}')
    covered += trail_replayed()
    verdict = 1 if host.desync or guest.desync else 0 if covered else 2
    casual.say(f'quadros refeitos com rastro ativo no host={covered} -> '
               + ('PASSOU', 'FALHOU (desync)', 'INCONCLUSIVO (sem super)')[verdict])
finally:
    for side in sides:
        side.stop_game()
    fake.close()

sys.exit(verdict)
