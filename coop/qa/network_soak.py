"""Loopback-only WinSock party under interrupted 180-entity transfers.

Run python -B -m qa.network_soak --players 4 --rounds 3 in an x86 VS shell.
Synthetic 24-hour host ticks, real guest parser and inputs. No game or assets.
"""
import argparse
import asyncio
from contextlib import suppress
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile
from unittest.mock import Mock

from net import server

ROOT = Path(__file__).resolve().parents[1]
BASE = 5184000


class Faults:
    """Only seat two sees the delayed frame, invalid stamp and partial FIN."""
    def __init__(self, port):
        self.port = port
        self.active = set()
        self.attempts = self.refs = self.stale = self.cuts = 0
        self.blocked = asyncio.Event()
        self.release = asyncio.Event()
        self.error = None

    async def accept(self, client, downstream):
        self.active.add(asyncio.current_task())
        self.attempts += 1
        attempt = self.attempts
        upstream = None
        jobs = []
        try:
            host, upstream = await asyncio.open_connection("127.0.0.1", self.port)

            async def controls():
                hello = await client.readline()
                if not hello.startswith(b"JOIN " if attempt == 1 else b"RESUME "):
                    raise ValueError("A reconnect tried to claim a fresh seat")
                upstream.write(hello)
                while True:
                    chunk = await client.read(4096)
                    if not chunk:
                        return
                    upstream.write(chunk)
                    await upstream.drain()

            async def snapshots():
                first = True
                while True:
                    line = await host.readline()
                    if not line:
                        return
                    if line.startswith((b"WREF ", b"WORLD ")):
                        tag, stamp, body = line.split(b" ", 2)
                        tick = int(stamp)
                        if first and tag != b"WORLD":
                            raise ValueError("Reference before complete bootstrap")
                        bootstrap, first = first, False
                        self.refs += int(tag == b"WREF")
                        if tick % 120 == 21:
                            self.blocked.set()
                            await asyncio.wait_for(self.release.wait(), 4)
                            self.release.clear()
                            self.blocked.clear()
                        elif tick % 120 == 59 and not bootstrap:
                            if tag != b"WREF":
                                raise ValueError("Expected a reference to corrupt")
                            self.stale += 1
                            line = b"WREF %d %d " % (tick, tick-2) + body.split(b" ", 1)[1]
                        elif tick % 120 == 84 and not bootstrap:
                            self.cuts += 1
                            downstream.write(line[:len(line)//2])
                            await downstream.drain()
                            return
                    downstream.write(line)
                    await downstream.drain()

            jobs = [asyncio.create_task(fn()) for fn in (controls, snapshots)]
            done, _ = await asyncio.wait(jobs, return_when=asyncio.FIRST_COMPLETED)
            for job in done:
                job.result()
        except (ConnectionError, BrokenPipeError):
            pass
        except Exception as exc:
            self.error = exc
        finally:
            for job in jobs:
                job.cancel()
            await asyncio.gather(*jobs, return_exceptions=True)
            if upstream:
                upstream.close()
            downstream.close()
            self.active.discard(asyncio.current_task())


def frame(tick, players, stale=False):
    phase = tick % 120
    owners = list(range(1, players+1)) + [0]*(4-players)
    if stale:
        owners[1] = 9999
    shift = 100+phase if 22 <= phase <= 41 else 100
    body = b" ".join(b"%d,Test,Moving,0,1,1,%d.345,25.435,88.111" % (i,shift)
                     for i in range(2,181))
    world = (b"WORLD %d 4 5 180 0 1,Ray,Shell,0,2,3,4,5,6,%d " %
             (tick, (16,32,128)[tick % 3])) + body + b"\n"
    if not 7300 < len(world) < 8192:
        raise ValueError("Expected near-limit world frame")
    extra = "".join(" 1 2 3 4 5" if slot<=players else " 0 0 0 0 0" for slot in (3,4))
    return (f"LIFE {tick} 0 0\nEXTRA {tick} {((1<<players)-1)&12}{extra}\n"
            f"OWNERS {tick} {' '.join(map(str, owners))}\nHEADING {tick} 1\nSAMPLES {tick} 0 0 0 0 0 0 0 0\n"
            f"STATE {tick} 1 2 3 1 4 5 6\n").encode()+world


async def run(folder, fixture, players, rounds):
    loop = asyncio.get_running_loop()
    ready = loop.create_future()
    route = Mock(record=b"LEVEL %d Water_10\n" % (BASE+1), first=BASE+1)
    code = sha256(fixture.read_bytes()).hexdigest()[:12]+"-"+sha256(frame(BASE,players)).hexdigest()[:24]
    relay = asyncio.create_task(server.serve(folder, 0, "127.0.0.1", capacity=players,
                                compatibility=code, route=route, ready=ready.set_result))
    tasks, guests, lines = [], [], [[] for _ in range(players)]
    proxy = faults = None
    level = "Water_10"
    total = 0

    async def monitor(job, rows):
        while True:
            raw = await job.stdout.readline()
            if not raw:
                return
            rows.append(raw.decode().strip())

    def read(name):
        with suppress(FileNotFoundError, PermissionError):
            return (folder/name).read_text().split()
        return []

    async def until(fn, what, timeout=4):
        deadline = loop.time()+timeout
        while not fn():
            if faults.error:
                raise faults.error
            if relay.done():
                relay.result()
            if loop.time() > deadline or any(g.returncode for g in guests):
                raise RuntimeError(f"Missing {what}, latest {[r[-3:] for r in lines]}, "
                                   f"peers {read('presence.txt')}, input {read('input2.txt')}, "
                                   f"exit codes {[p.returncode for p in guests]}")
            await asyncio.sleep(.008)

    async def presence(count, mask):
        expected = [mask, *range(1,count+1), *([0]*(4-count))]
        await until(lambda: read("presence.txt")==list(map(str,expected)), f"roster {expected}")

    async def seen(tick, exclude=False):
        prefix = f"FRAME {tick} {level} "
        await until(lambda: all(any(r.startswith(prefix) for r in rows[-4:])
                                for i, rows in enumerate(lines) if not exclude or i!=1), prefix)

    def publish(tick, stale=False):
        nonlocal total
        record = frame(tick, players, stale)
        total += len(record)
        with (folder/"world.txt").open("ab") as out:
            out.write(record)

    async def span(first, last):
        for n in range(first,last+1):
            publish(n)
            await asyncio.sleep(.008)

    async def mask(value):
        def accepted():
            fields = read("input2.txt")
            return (fields[1:2]==[str(value)] and
                    (not value or fields[3:]==["32768"]))
        await until(accepted, f"P2 control {value} with live camera heading")

    async def verify_angles(resumes):
        for seat in range(1,players+1):
            generation = players+resumes if seat==2 and resumes else seat
            expected = ["4" if seat==2 else "8", str(generation), str(seat*16384)]
            await until(lambda: read(f"input{seat}.txt")[1:]==expected,
                        f"P{seat} mask, lease and heading {expected}")

    try:
        port = await asyncio.wait_for(ready, 3)
        faults = Faults(port)
        proxy = await asyncio.start_server(faults.accept, "127.0.0.1", 0)
        for player in range(1,players+1):
            dest = proxy.sockets[0].getsockname()[1] if player==2 else port
            job = await asyncio.create_subprocess_exec(str(fixture), str(dest), code, str(player),
                    str(rounds), cwd=folder, stdout=asyncio.subprocess.PIPE)
            guests.append(job)
            tasks.append(asyncio.create_task(monitor(job,lines[player-1])))
            await presence(player, (1<<player)-1)
        all_ready = (1<<players)-1
        for r in range(rounds):
            base = BASE+120*r
            await span(base+1,base+20)
            await seen(base+20)
            await verify_angles(2*r)
            publish(base+21)
            await until(faults.blocked.is_set, "delay barrier")
            await span(base+22,base+41)
            await seen(base+41,True)
            await until(lambda: f"STALL {base+20}" in lines[1], "held P2 snapshot")
            await mask(0)
            faults.release.set()
            await seen(base+41)
            await span(base+42,base+58)
            await seen(base+58)
            await mask(4)
            publish(base+59)
            await presence(players, all_ready&~2)
            await presence(players, all_ready)
            # A stale occupant's first frame on an otherwise genuine recovery.
            publish(base+60,True)
            await seen(base+60,True)
            await span(base+61,base+66)
            await seen(base+66)
            await verify_angles(2*r+1)
            await span(base+67,base+74)
            publish(base+75)
            await mask(20)
            await span(base+76,base+83)
            await seen(base+83)
            await mask(4)
            publish(base+84)
            await presence(players, all_ready&~2)
            level = "Jail_20" if level=="Water_10" else "Water_10"
            route.first = base+85
            route.record = f"LEVEL {route.first} {level}\n".encode()
            publish(base+85)
            await seen(base+85,True)
            await presence(players, all_ready)
            await span(base+86,base+119)
            await seen(base+119)
            await verify_angles(2*r+2)
            if r+1 < rounds:
                publish(base+120)
                await seen(base+120)
            print(f"PASS round {r+1} {level}, 180 entities, stalled P2, stale reference, partial FIN",flush=True)
        publish(BASE+120*rounds)
        await asyncio.wait_for(asyncio.gather(*(job.wait() for job in guests)),5)
        await asyncio.gather(*tasks)
        if any(job.returncode for job in guests) or any(row[-1]!="LEFT" for row in lines):
            raise RuntimeError("One or more guests failed to leave")
        for seat, rows in enumerate(lines,1):
            poses = [row.split() for row in rows if row.startswith("FRAME ")]
            ticks = [int(p[1]) for p in poses]
            generations = sorted({int(p[3]) for p in poses})
            expected = [2,*range(players+1,players+1+2*rounds)] if seat==2 else [seat]
            if generations!=expected or ticks!=sorted(set(ticks)):
                raise RuntimeError(f"P{seat} incorrect generations {generations} or duplicate poses")
            if seat==2 and (any(t%120 in (59,60,84) for t in ticks) or
                            rows.count("RETRY")!=2*rounds or sum(int(p[5]) for p in poses)!=2*rounds):
                raise RuntimeError("Stale actor, partial frame or wrong restart count")
        if faults.stale!=rounds or faults.cuts!=rounds or faults.attempts!=1+2*rounds:
            raise RuntimeError("Unexpected reconnect count")
        await presence(0,0)
        print(f"PASS {players} WinSock guests, {total} host bytes, {faults.refs} P2 references, "
              f"{2*rounds} recoveries, lease and actor continuity, all seats released")
    finally:
        for proc in guests:
            if proc.returncode is None:
                proc.kill()
                await proc.wait()
        if proxy:
            proxy.close()
            await proxy.wait_closed()
        for task in [relay,*tasks,*(faults.active if faults else [])]:
            task.cancel()
        await asyncio.gather(relay,*tasks,*(faults.active if faults else []),return_exceptions=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--players",type=int,choices=(2,3,4),default=2)
    parser.add_argument("--rounds",type=int,default=2)
    args = parser.parse_args()
    if not 1<=args.rounds<=100:
        parser.error("Use 1 through 100 rounds")
    with tempfile.TemporaryDirectory(prefix="oso-soak-") as work:
        folder = Path(work)
        fixture = folder/"test_guest_stress.exe"
        includes = ["/I"+str(ROOT/name) for name in (".","net","view","world","labels","checkpoint_state")]
        subprocess.run(["cl","/nologo","/std:c11","/W3","/D_CRT_SECURE_NO_WARNINGS",*includes,
                        str(ROOT/"net/test_guest_stress.c"),"/Fe"+str(fixture)],cwd=folder,check=True)
        asyncio.run(run(folder,fixture,args.players,args.rounds))


if __name__=="__main__":
    main()
