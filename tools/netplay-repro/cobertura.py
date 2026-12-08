"""How much a capture exercised the failing case: replayed steps while the 8F objects were active and changing.
Usage: python cobertura.py <eos folder> [<eos folder> ...]
State f+1 is what the step with the inputs of frame f produced; a replay of that step rewrote it."""
import pathlib
import sys

RECORDS = (0x65E0, 0x66A0, 0x69A0, 0x6760, 0x6820, 0x68E0)  # 0xC0-byte records that diverged on 04/12

for folder in map(pathlib.Path, sys.argv[1:]):
    for events in sorted(folder.glob('ranked-fight-*.txt')):
        size, replayed = 0, set()
        for line in events.read_text().splitlines():
            part = line.split()
            if part[0] == 'bytes':
                size = int(part[1])
            elif part[0] == 'apply' and part[4] != '0':
                replayed.add(int(part[1]))
        frames = active = moving = replay_active = replay_moving = 0
        previous = None
        with open(events.with_suffix('.bin'), 'rb') as stream:
            while True:
                stream.seek(frames * size)
                block = stream.read(size)
                if len(block) < size:
                    break
                records = [block[at:at + 0xC0] for at in RECORDS]
                live = [r for r in records if r[0] == 1 and r[1] == 1 and r[0x20] == 0x8F]
                active += bool(live)
                if previous is not None:
                    changed = bool(live) and records != previous
                    moving += changed
                    if frames - 1 in replayed:
                        replay_active += bool(live)
                        replay_moving += changed
                previous = records
                frames += 1
        print(f'{folder.parent.name} {events.stem}: quadros={frames} refeitos={len(replayed)} | objetos ativos={active} '
              f'mudando={moving} | passos refeitos com objetos ativos={replay_active}, mudando={replay_moving}')
