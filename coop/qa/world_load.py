"""Replay captured host records through both native relay output modes.

python -B -m qa.world_load PATH_TO_SESSION.world.log [--transfer 121] [--native]

No sockets or engine. Compare actual transport writes for a simulated fully
ready party, with one complete host frame available per poll. Omit lobby,
control, name, vote and LEVEL messages. SAMPLES use a neutral acknowledgement
because the input publication history is absent. Rates are 60 Hz estimates,
not captured TCP throughput. --native needs an x86 MSVC developer shell.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile

from net.server import LiveSeats, Peer, Stream

ROOT = Path(__file__).resolve().parents[1]


class Sink:
    def __init__(self):
        self.calls = 0
        self.total = 0
        self.output = bytearray()

    def is_closing(self):
        return False

    def get_write_buffer_size(self):
        return 0

    def write(self, block):
        self.calls += 1
        self.total += len(block)
        self.output.extend(block)


def audience(count, references):
    seats = LiveSeats(count)
    peers = []
    for slot in range(1, count+1):
        peer = Peer({}, seats)
        peer.lease = seats.join()
        peer.slot = slot
        peer.link = Sink()
        seats.identities[slot-1] = peer.lease.generation
        seats.ready(peer.lease, seats.snapshot().epoch)
        peer.roster = (1 << count)-1
        peer.references = references
        for key in ("details", "timed", "active", "keys", "samples", "extra", "scenes",
                    "gates", "health", "flags", "cells", "credits", "platforms", "riders"):
            setattr(peer, key, True)
        peers.append(peer)
    return peers


def replay(path, transfers=(), native=None):
    with path.open("rb") as src:
        seats = max((i for line in src if line.startswith(b"OWNERS ")
                     for i, owner in enumerate(line.split()[2:], 1) if owner != b"0"), default=2)
    seats = max(2, seats)
    plain, compact = audience(seats, False), audience(seats, True)
    stream = Stream(path)
    stream.offset = 0
    worlds = refs = full_bytes = ref_bytes = 0
    transcripts = [bytearray() for _ in plain]
    start = True
    while stream.offset < path.stat().st_size:
        before = stream.offset
        for kind, tick, raw in stream.poll():
            if start:
                for peer in compact:
                    peer.batch = bytearray()
                if tick in transfers:
                    for peer in plain + compact:
                        peer.level_record = b"LEVEL %d" % tick
                start = False
            for peer in plain + compact:
                peer.send(kind, tick, raw)
            if kind != b"WORLD":
                continue
            start = True
            worlds += 1
            for index, (old, new) in enumerate(zip(plain, compact)):
                new.flush_batch()
                full = old.link.output.splitlines(keepends=True)
                wire = new.link.output.splitlines(keepends=True)
                old.link.output.clear()
                new.link.output.clear()
                if full[:-1] != wire[:-1] or full[-1] != raw:
                    raise ValueError(f"Side record changed at seat {index+1} tick {tick}")
                if wire[-1].startswith(b"WREF "):
                    refs += 1
                    if tick in transfers:
                        raise ValueError("Reference crossed a transfer")
                elif wire[-1] != raw:
                    raise ValueError("Unexpected world format")
                full_bytes += len(raw)
                ref_bytes += len(wire[-1])
                if native:
                    transcripts[index].extend(wire[-1])
                    transcripts[index].extend(raw)
        if stream.offset == before:
            raise ValueError("Incomplete host capture")
    if not worlds or not start or not stream.at_end():
        raise ValueError("Expected complete paired host frames")
    if native:
        for transcript in transcripts:
            subprocess.run([str(native), "--replay"], input=transcript, check=True, timeout=30)
    total = sum(p.link.total for p in plain)
    encoded = sum(p.link.total for p in compact)
    return dict(seats=seats, frames=worlds, capture=path.stat().st_size,
                references=refs, world_before=full_bytes, world_after=ref_bytes,
                bytes_before=total, bytes_after=encoded,
                writes_before=sum(p.link.calls for p in plain),
                writes_after=sum(p.link.calls for p in compact),
                reduction_percent=round(100*(total-encoded)/total, 2),
                estimated_seat_kBps_before=round(total*60/worlds/seats/1000, 2),
                estimated_seat_kBps_after=round(encoded*60/worlds/seats/1000, 2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", type=Path)
    parser.add_argument("--transfer", action="append", type=int, default=[])
    parser.add_argument("--native", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="world-ref-") as work:
        native = None
        if args.native:
            native = Path(work)/"test_world_ref.exe"
            subprocess.run(["cl", "/nologo", "/std:c11", "/W4", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                            str(ROOT/"net/test_world_ref.c"), "/Fe"+str(native)], cwd=work, check=True)
        for path in args.paths:
            print(path.name, replay(path, args.transfer, native), flush=True)


if __name__ == "__main__":
    main()
