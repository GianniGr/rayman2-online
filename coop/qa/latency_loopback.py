"""Paced, one-way input loss and expiry on loopback. Requires an x86 VS shell."""
import asyncio
from contextlib import suppress
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile
from unittest.mock import Mock

from net import server
from qa.network_soak import ROOT


async def exercise(folder, fixture):
    loop = asyncio.get_running_loop()
    ready = loop.create_future()
    route = Mock(record=b"LEVEL 1 Water_10\n", first=1)
    code = sha256(fixture.read_bytes()).hexdigest()[:12]+"-"+sha256(route.record).hexdigest()[:24]
    statuses, events, jobs = [], [], set()
    relay = asyncio.create_task(server.serve(folder, 0, "127.0.0.1", compatibility=code,
                                route=route, ready=ready.set_result,
                                status=server.SessionStatus(1,2,statuses.append)))
    upstream_blocked = quiet = blackhole = False
    reconnects = dropped = silent = 0
    active = guest = proxy = None
    background = []

    def fields(name):
        with suppress(FileNotFoundError,PermissionError):
            return (folder/name).read_text().split()
        return []

    async def host_frames():
        tick = 0
        while True:
            if not quiet:
                tick += 1
                sample = fields("input1.txt")
                generation,seq = (sample[2],sample[0]) if len(sample)>=3 else ("0","0")
                with (folder/"world.txt").open("ab") as out:
                    out.write((f"LIFE {tick} 0 0\nOWNERS {tick} 1 0 0 0\n"
                               f"SAMPLES {tick} {generation} {seq} 0 0 0 0 0 0\n"
                               f"STATE {tick} 1 2 3 1 4 5 6\nWORLD {tick} 4 5 0 0\n").encode())
            await asyncio.sleep(.025)

    async def proxy_connection(client, writer):
        nonlocal active, reconnects, dropped, silent
        task = asyncio.current_task()
        jobs.add(task)
        upstream = None
        pumps = []
        try:
            hello = await client.readline()
            if hello.startswith(b"RESUME "):
                reconnects += 1
            elif reconnects or not hello.startswith(b"JOIN "):
                raise ValueError("Unexpected fallback join")
            if blackhole:
                silent += 1
                await client.read()
                return
            host, upstream = await asyncio.open_connection("127.0.0.1",port)
            upstream.write(hello)
            active = writer

            async def pipe(reader, target, controls):
                nonlocal dropped
                while True:
                    raw = await reader.readline()
                    if not raw:
                        return
                    if controls and upstream_blocked and raw.startswith(b"INPUTT "):
                        dropped += 1
                        continue
                    target.write(raw)
                    await target.drain()
            pumps = [asyncio.create_task(pipe(client,upstream,True)),
                     asyncio.create_task(pipe(host,writer,False))]
            await asyncio.wait(pumps,return_when=asyncio.FIRST_COMPLETED)
        finally:
            for pump in pumps:
                pump.cancel()
            await asyncio.gather(*pumps,return_exceptions=True)
            for stream in (upstream,writer):
                if stream:
                    stream.close()
                    with suppress(OSError):
                        await stream.wait_closed()
            jobs.discard(task)

    async def listen():
        while True:
            raw = await guest.stdout.readline()
            if not raw:
                return
            events.append(raw.decode().strip())

    async def until(fn, timeout=4):
        deadline = loop.time()+timeout
        while not fn():
            if loop.time()>deadline or guest.returncode:
                raise RuntimeError(f"Unexpected P1 state {guest.returncode}, events {events}, "
                                   f"host {statuses[-2:]}, input {fields('input1.txt')}")
            if relay.done():
                relay.result()
            await asyncio.sleep(.01)

    try:
        port = await asyncio.wait_for(ready,3)
        proxy = await asyncio.start_server(proxy_connection,"127.0.0.1",0)
        guest = await asyncio.create_subprocess_exec(str(fixture),str(proxy.sockets[0].getsockname()[1]),
                        code,cwd=folder,stdout=asyncio.subprocess.PIPE)
        background = [asyncio.create_task(listen()), asyncio.create_task(host_frames())]
        await until(lambda:"ACK" in events and fields("input1.txt")[1:]==["4","1"])
        start = loop.time()
        upstream_blocked = True
        await until(lambda:fields("input1.txt")==["0","0"])
        released = loop.time()-start
        await until(lambda:"INPUT DELAY" in events)
        warned = loop.time()-start
        if not .25 < released < warned or not 1.1 < warned < 3 or dropped < 5:
            raise RuntimeError((released,warned,dropped))
        upstream_blocked = False
        await until(lambda:"CLEAR" in events and fields("input1.txt")[1:]==["4","1"])
        print(f"PASS one-way loss, {dropped} commands withheld, release {released:.2f}s, "
              f"guest notice {warned:.2f}s, neutral ACK before movement", flush=True)
        quiet = True
        active.close()
        await until(lambda:"SEAT RESTORED - WAITING" in events)
        await asyncio.sleep(.25)
        if "RESTORED" in events or fields("input1.txt")[1:2]!=["0"]:
            raise RuntimeError("Replayed control or stale baseline on return")
        quiet = False
        await until(lambda:"RESTORED" in events and fields("input1.txt")[1:]==["4","2"])
        print("PASS seat restored on lease 2, neutral while waiting for fresh host",flush=True)
        start = loop.time()
        blackhole = quiet = True
        active.close()
        await until(lambda:any("P1 reserved for reconnect" in row for row in statuses[-2:]))
        await until(lambda:"Link lost - select Connect" in events,11)
        elapsed = loop.time()-start
        await until(lambda:statuses and "P1 open" in statuses[-1])
        await asyncio.wait_for(guest.wait(),3)
        if (guest.returncode or silent<2 or reconnects!=1+silent or not 7.8<elapsed<9.5 or
                "RECONNECTING P1 - 1S" not in events or fields("input1.txt")!=["0","0"]):
            raise RuntimeError((guest.returncode,events,silent,reconnects,elapsed))
        print(f"PASS {silent} unanswered retries, expiry {elapsed:.2f}s, lease released, controls neutral")
    finally:
        if guest and guest.returncode is None:
            guest.kill()
            await guest.wait()
        if proxy:
            proxy.close()
            await proxy.wait_closed()
        pending = [*background,*jobs,relay]
        for task in pending:
            task.cancel()
        await asyncio.gather(*pending,return_exceptions=True)


def main():
    with tempfile.TemporaryDirectory(prefix="oso-latency-") as work:
        folder = Path(work)
        fixture = folder/"test_guest_latency.exe"
        includes = ["/I"+str(ROOT/name) for name in (".","net","view","world","labels","checkpoint_state")]
        subprocess.run(["cl","/nologo","/std:c11","/W3","/D_CRT_SECURE_NO_WARNINGS",*includes,
                        str(ROOT/"net/test_guest_latency.c"),"/Fe"+str(fixture)],cwd=folder,check=True)
        asyncio.run(exercise(folder,fixture))


if __name__=="__main__":
    main()
