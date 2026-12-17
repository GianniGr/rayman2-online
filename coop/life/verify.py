"""Read-only verifier for a Morb_00 regression run. Does not launch the game."""
import argparse
from pathlib import Path
from math import dist


def verify(folder, slot, wipe=False):
    data = [x.split() for x in (folder / 'life.txt').read_text().splitlines()]
    frames = {int(x[1]): tuple(map(int, x[2:])) for x in data if x[0] == 'LIFE'}
    deaths = [tuple(map(int, x[1:])) for x in data if x[0] == 'DEATH']
    assert deaths[0] == (120, slot), deaths
    records = (folder / 'world.txt').read_text().splitlines()
    hp = {int(x[1]): tuple(map(int, x[2:4])) for x in map(str.split, records) if x[0] == 'WORLD'}
    xyz = {int(x[1]): (tuple(map(float, x[2:5])), tuple(map(float, x[6:9])))
           for x in map(str.split, records) if x[0] == 'STATE' and x[5] == '1'}
    first = min(t for t, pair in hp.items() if pair[slot - 1] == 0)
    assert hp[first-1][slot-1] > 0
    assert all(t in xyz and t in hp for t in range(first, max(hp)+1))
    for tick in range(120, 300 if wipe else 721, 60):
        assert frames[tick][:2] == (slot, (720-tick)//60), (tick, frames[tick])
    if wipe:
        assert (300, 3-slot) in deaths and frames[300][:2] == (3, 0)
        assert max(hp) >= first + 240
        assert all(hp[t] == (0, 0) and xyz[t] == xyz[first+180]
                   for t in range(first+180, max(hp)+1))
        print("Team wipe retained both deaths, continued simulation broadcasts and froze both heroes.")
        return
    restored = min(t for t in sorted(hp) if t > first and hp[t][slot-1] > 0)
    assert restored >= first + 600
    assert frames[120 + restored - first][:2] == (0, 0)
    assert all(hp[t][2-slot] > 0 and hp[t][slot-1] == 0 for t in range(first, restored))
    assert len({xyz[t][slot-1] for t in range(first, restored)}) == 1
    assert len({xyz[t][2-slot] for t in range(first, restored)}) > 1
    assert 0.9 <= dist(*xyz[restored]) <= 2.1
    print("Seat", slot, "down at world tick", first, "restored at", restored,
          "after", restored-first, "steps. Separation", round(dist(*xyz[restored]), 3))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder', type=Path)
    p.add_argument('--slot', type=int, choices=(1, 2), default=2)
    p.add_argument('--wipe', action='store_true')
    if not __debug__:
        p.error('Assertions must be enabled')
    a = p.parse_args()
    verify(a.folder, a.slot, a.wipe)
