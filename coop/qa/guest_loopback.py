"""Exercise the actual WinSock guest against the relay with synthetic host poses.

Run python -B -m qa.guest_loopback from an x86 Visual Studio developer shell.
No game executable, installed assets or external destination are used.
"""
import asyncio
import argparse
import socket
from contextlib import suppress
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile
from unittest.mock import Mock

from net import server
from net.client import Client
from .rejoin_live import Proxy

ROOT = Path(__file__).resolve().parents[1]


async def probe(fixture, port, code, expected):
    child = await asyncio.create_subprocess_exec(str(fixture), str(port), code, "probe",
                                                cwd=fixture.parent, stdout=asyncio.subprocess.PIPE)
    try:
        out, _ = await asyncio.wait_for(child.communicate(), 8)
    finally:
        if child.returncode is None:
            child.kill()
            await child.wait()
    if child.returncode or out.decode().strip() != expected:
        raise RuntimeError(f"Expected {expected}, received {out!r} ({child.returncode})")
    print("PASS", expected, flush=True)


async def broken_endpoints(fixture, code):
    async def simulate(reply, expected):
        async def answer(reader, writer):
            try:
                await reader.readline()
                writer.write(reply)
                await writer.drain()
                if expected.startswith(("Join timed", "No reply")):
                    await reader.read()
            finally:
                writer.close()

        async with await asyncio.start_server(answer, "127.0.0.1", 0) as listener:
            await probe(fixture, listener.sockets[0].getsockname()[1], code, expected)

    with socket.socket() as refused:
        refused.bind(("127.0.0.1", 0))
        await probe(fixture, refused.getsockname()[1], code, "Refused - start server")
    await asyncio.gather(
        simulate(b"HTTP/1.1 400 Bad Request\r\n", "Wrong server - check port"),
        simulate(b"ID 1\n", "Protocol - use same ZIP"),
        simulate(b"COMPAT 1\n", "Join dropped - retry"),
        simulate(b"COMPAT 1\nID 2\nSTATE 1 1 2 3 1 4 5 6\nWORLD 1 3 3 0 0\n", "Join timed out - retry"),
        simulate(b"", "No reply - check IP and port"))


class RecoveryFaults:
    """Interpose only on the first two recovery attempts, never on a game."""
    def __init__(self, port):
        self.proxy = Proxy(port)
        self.attempt = 0
        self.silent = self.dropped = False

    async def accept(self, client, writer):
        self.attempt += 1
        attempt = self.attempt
        if attempt not in (2, 3):
            return await self.proxy.accept(client, writer)
        task = asyncio.current_task()
        self.proxy.pending.add(task)
        relay = None
        try:
            line = await asyncio.wait_for(client.readline(), 2)
            if (not line.startswith(b"RESUME ") or
                    sha256(line[7:].strip()).digest() != self.proxy.links[0].get("token")):
                return
            if attempt == 2:
                # TCP opened but the server never replied. The client must
                # retire this attempt without forfeiting its original seat.
                self.silent = not await asyncio.wait_for(client.read(1), 4)
                return
            incoming, relay = await asyncio.open_connection("127.0.0.1", self.proxy.port)
            relay.write(line)
            await relay.drain()
            greeting = await asyncio.wait_for(incoming.readline(), 2)
            if greeting == b"ID 2\n" and (await incoming.readline()).startswith(b"TOKEN "):
                writer.write(greeting)
                await writer.drain()
                self.dropped = True
        except (OSError, asyncio.TimeoutError):
            pass
        finally:
            if relay:
                relay.close()
            writer.close()
            self.proxy.pending.discard(task)

    def verify(self):
        links = self.proxy.links
        if not (self.silent and self.dropped and self.attempt == 5 and len(links) == 3 and
                all(p.get("seat") == 2 and p.get("token") for p in links) and
                len({p["token"] for p in links}) == 3 and
                all(new.get("proof") == old["token"] for old, new in zip(links, links[1:]))):
            raise RuntimeError("Unexpected resume sequence or proof rotation")


async def exercise(folder, fixture, unstable=False):
    ready = asyncio.get_running_loop().create_future()
    route = Mock(record=b"LEVEL 1 Bast_20\n", first=1, level="Bast_20")
    # Keep one full legacy run under the recovery fault proxy. The other
    # exercises the strict packaged handshake on initial join and both retries.
    code = None if unstable else (sha256(fixture.read_bytes()).hexdigest()[:12] + "-" +
                                  sha256(route.record).hexdigest()[:24])
    relay = asyncio.create_task(server.serve(folder, 0, "127.0.0.1", compatibility=code,
                                            ready=ready.set_result, route=route))
    guest = steady = pulse = proxy = faults = None

    async def heartbeat():
        while True:
            await steady.send(0)
            await asyncio.sleep(.05)

    async def expect(name, value):
        loop = asyncio.get_running_loop()
        deadline = loop.time() + (7.8 if unstable else 3)
        while loop.time() < deadline:
            with suppress(FileNotFoundError, PermissionError):
                if (folder/name).read_text().strip() == value:
                    return
            if relay.done():
                relay.result()
            if guest and guest.returncode is not None and guest.returncode:
                raise RuntimeError(f"Guest stopped before {name} reached {value}")
            await asyncio.sleep(.025)
        diagnosis = {item: (folder/item).read_text().strip() for item in
                     ("presence.txt","leases.txt","input2.txt") if (folder/item).is_file()}
        raise RuntimeError(f"Timed out waiting for {name} = {value}, observed {diagnosis}")

    async def control(mask):
        loop = asyncio.get_running_loop()
        deadline = loop.time() + 2
        while loop.time() < deadline:
            with suppress(FileNotFoundError, PermissionError):
                fields = (folder/"input2.txt").read_text().split()
                if len(fields) >= 2 and int(fields[0]) > 0 and int(fields[1]) == mask:
                    return
            await asyncio.sleep(.02)
        raise RuntimeError(f"Missing guest heartbeat with mask {mask}")

    def frame(tick, deaths=0, owner=2, x=1, scene=0, movie=None):
        companion = f"MOVIE {tick} {scene} {movie}\n" if movie else ""
        with (folder/"world.txt").open("ab") as stream:
            stream.write((f"LIFE {tick} {deaths} 0\nSCENE {tick} {scene}\n"
                          f"OWNERS {tick} 1 {owner} 0 0\n{companion}"
                          f"STATE {tick} {x} 2 3 1 4 5 6\n"
                          f"WORLD {tick} 4 5 1 0 42,Lift,Door,0,1,1,2,3,4,16\n").encode())

    async def pose(tick, level, deaths, lease, history, change=0, restart=0):
        if unstable and tick > 102:
            lease += 1  # Unconfirmed rotation reserved a new transport lease.
        line = (await asyncio.wait_for(guest.stdout.readline(), 3)).decode().strip()
        expected = f"POSE {tick} {level} {deaths} {lease} {history} {change} {restart}"
        if line != expected:
            raise RuntimeError(f"Expected {expected}, received {line!r}")
        print(line, flush=True)

    try:
        port = await asyncio.wait_for(ready, 3)
        if code:
            other = lambda digit: "f" if digit != "f" else "0"
            await probe(fixture, port, other(code[0])+code[1:], "Build differs - use same ZIP")
            await probe(fixture, port, code[:-1]+other(code[-1]), "Game data differs - run Setup")
            await probe(fixture, port, code+"\n", "Invalid code - run Setup")
            reader, writer = await asyncio.open_connection("127.0.0.1", port)
            writer.write(f"JOIN 1 {code}\n".encode())
            await writer.drain()
            steady = Client(reader, writer, 1)
            if await reader.readline() != b"COMPAT 1\n" or await reader.readline() != b"ID 1\n":
                raise RuntimeError("Compatibility failure consumed a slot")
        else:
            steady = await Client.connect(f"127.0.0.1:{port}")
        if unstable:
            faults = RecoveryFaults(port)
            proxy = await asyncio.start_server(faults.accept, "127.0.0.1", 0)
            port = proxy.sockets[0].getsockname()[1]
        pulse = asyncio.create_task(heartbeat())
        await expect("presence.txt", "1 1 0 0 0")
        # A previous occupant's cache cannot enter gameplay on a fresh claim.
        frame(100, owner=99, scene=1, movie="102 99")
        guest = await asyncio.create_subprocess_exec(str(fixture), str(port), *([code] if code else []), cwd=folder,
                                                     stdout=asyncio.subprocess.PIPE)
        await expect("presence.txt", "3 1 2 0 0")
        if code:
            await probe(fixture, port, code, "Server full - try later")
        frame(101, deaths=3)
        await asyncio.sleep(.06)
        frame(102, scene=2, movie="102 102")
        await pose(102, "Bast_20", 0, 2, 0)
        await expect("presence.txt", "1 1 2 0 0")
        # Switch map while the old socket is gone. The actor identity stays
        # at 2 through both recoveries while the connection lease rotates.
        route.first = 103
        route.level = "Jail_20"
        route.record = b"LEVEL 103 Jail_20 1 2 3 4 5\n"
        frame(103, deaths=3)
        await expect("presence.txt", "3 1 2 0 0")
        frame(104, deaths=2)
        await pose(104, "Jail_20$4$5", 2, 3, 0, restart=1)
        frame(105)
        await pose(105, "Jail_20$4$5", 0, 3, 1)
        await expect("presence.txt", "1 1 2 0 0")
        frame(106, deaths=3)
        await expect("presence.txt", "3 1 2 0 0")
        frame(107, deaths=3)
        await asyncio.sleep(.06)
        frame(108)
        await pose(108, "Jail_20$4$5", 0, 4, 0, restart=1)
        frame(109)
        await pose(109, "Jail_20$4$5", 0, 4, 1)
        await control(4)
        # A partial next frame must not displace the last paired pose. The
        # client should release the old input while maintaining the lease.
        with (folder/"world.txt").open("ab") as stream:
            stream.write(b"LIFE 110 0 0\nOWNERS 110 1 2 0 0\nSTATE 110 7 2 3 1 4 5 6\n")
        notice = await asyncio.wait_for(guest.stdout.readline(), 3)
        if notice.strip() != b"STALL 109":
            raise RuntimeError(f"Missing last-good-world hold, received {notice!r}")
        await control(0)
        await expect("presence.txt", "3 1 2 0 0")
        with (folder/"world.txt").open("ab") as stream:
            stream.write(b"WORLD 110 4 5 0 0\n")
        await pose(110, "Jail_20$4$5", 0, 4, 1)
        await control(4)
        # The completed 110 was at x=7. A six-unit warp must start a
        # fresh trail. The next ordinary move may interpolate again.
        frame(111, x=1)
        await pose(111, "Jail_20$4$5", 0, 4, 1)
        frame(112, x=2)
        await pose(112, "Jail_20$4$5", 0, 4, 2)
        route.first, route.level = 113, "Learn_10"
        route.record = b"LEVEL 113 Learn_10\n"
        frame(113, scene=113, movie="57 113")
        await pose(113, "Learn_10", 0, 4, 0, change=1)
        frame(114, scene=113, movie="57 113")
        await pose(114, "Learn_10", 0, 4, 0)
        # A continuing scene lock alone must not authorize playback.
        frame(115, scene=113)
        await pose(115, "Learn_10", 0, 4, 0)
        frame(116)
        await pose(116, "Learn_10", 0, 4, 1)
        if await asyncio.wait_for(guest.wait(), 3):
            raise RuntimeError("WinSock fixture failed")
        await expect("presence.txt", "1 1 0 0 0")
        await expect("input2.txt", "0 0")
        if faults:
            faults.verify()
            print("PASS silent retry, lost rotated proof, two confirmed resumes, five TCP attempts")
    finally:
        if guest and guest.returncode is None:
            guest.kill()
            await guest.wait()
        if pulse:
            pulse.cancel()
            await asyncio.gather(pulse, return_exceptions=True)
        if steady:
            await steady.close()
        if proxy:
            proxy.close()
            await proxy.wait_closed()
            await faults.proxy.close()
        relay.cancel()
        await asyncio.gather(relay, return_exceptions=True)
    if code:
        await broken_endpoints(fixture, code)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--unstable", action="store_true", help="Drop two recovery handshakes")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="oso-guest-") as work:
        folder = Path(work)
        fixture = folder/"test_guest.exe"
        includes = ["/I"+str(ROOT/name) for name in (".", "net", "view", "world", "labels", "checkpoint_state")]
        subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/D_CRT_SECURE_NO_WARNINGS",
                        *includes, str(ROOT/"net/test_guest.c"), "/Fe"+str(fixture)],
                       cwd=folder, check=True, timeout=60)
        subprocess.run([str(fixture)], cwd=folder, check=True, timeout=5)
        asyncio.run(exercise(folder, fixture, args.unstable))
        print("PASS guest transcript, mid-session join, two automatic resumes, stalled frame, controls and leave")


if __name__ == "__main__":
    main()
