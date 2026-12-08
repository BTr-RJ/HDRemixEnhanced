"""First frame where the two PCs' full state traces differ.
Usage: python comparar.py <eos folder of PC A> <eos folder of PC B> [fight number, default: each until the first difference]
State f is the one before the inputs of frame f, so it depends only on inputs below f."""
import pathlib
import sys

a, b = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
def events(folder, number):
    size, applied, replayed = 0, {}, {}
    for line in (folder / f'ranked-fight-{number}.txt').read_text().splitlines():
        part = line.split()
        if part[0] == 'bytes':
            size = int(part[1])
        elif part[0] == 'apply':
            frame = int(part[1])
            applied[frame] = (part[2], part[3])  # the last one wins: the corrected inputs
            if part[4] != '0':
                replayed[frame] = replayed.get(frame, 0) + 1
    return size, applied, replayed


def compare(number):
    (size, ina, ra), (other, inb, rb) = events(a, number), events(b, number)
    if size != other or not size:
        sys.exit(f'tamanhos diferentes ou ausentes: {size} x {other}')
    with open(a / f'ranked-fight-{number}.bin', 'rb') as fa, open(b / f'ranked-fight-{number}.bin', 'rb') as fb:
        frame = 0
        while True:
            x, y = fa.read(size), fb.read(size)
            if len(x) < size or len(y) < size:
                print(f'luta {number}: nenhum estado diferente em {frame} quadros')
                return False
            if x != y:
                wrong = [f for f in range(frame) if ina.get(f) != inb.get(f)]
                diff = [i for i in range(size) if x[i] != y[i]]
                print(f'luta {number}: primeiro estado diferente no quadro {frame}; {len(diff)} bytes')
                print('  entradas anteriores iguais' if not wrong else f'  ENTRADAS DIFEREM desde o quadro {wrong[0]}')
                print('  ' + ' '.join(f'{i:05X}={x[i]:02X}/{y[i]:02X}' for i in diff[:60]))
                for f in range(max(0, frame - 6), frame + 2):
                    print(f'  quadro {f}: entradas {ina.get(f)} | {inb.get(f)}; refeito A={ra.get(f, 0)} B={rb.get(f, 0)}')
                for tag, stream, raw in (('A', fa, x), ('B', fb, y)):
                    pathlib.Path(f'primeiro-diferente-{tag}-{number}-{frame}.bin').write_bytes(raw)
                return True
            frame += 1


def numbers(folder):
    return {int(p.stem.rsplit('-', 1)[1]) for p in folder.glob('ranked-fight-*.bin')}


wanted = [int(sys.argv[3])] if len(sys.argv) > 3 else sorted(numbers(a) & numbers(b))
if not wanted:
    sys.exit('nenhuma luta com registro nos dois PCs')
for n in wanted:
    if compare(n):
        break  # the first fight that diverged is enough
