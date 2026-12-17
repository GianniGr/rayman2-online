"""Exercise the menu server subprocess on loopback with a temporary story."""
import asyncio
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from net import host
from net.client import Client
from net.protocol import MAX_LINE


LOCAL = "127.0.0.1"
CODE = "0123456789ab-" + "cdef" * 6


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


async def join(port, slot):
    reader, writer = await asyncio.open_connection(LOCAL, port, limit=MAX_LINE)
    try:
        writer.write(f"JOIN 1 {CODE}\n".encode())
        check(await reader.readline() == b"COMPAT 1\n", "No compatibility acknowledgement")
        check(await reader.readline() == f"ID {slot}\n".encode(), "Wrong seat assigned")
        writer.write(b"ACTIVE\nSCENES\nBASELINE\n")
        return Client(reader, writer, slot)
    except BaseException:
        writer.close()
        raise


async def heartbeat(client):
    while True:
        await client.send(0)
        await asyncio.sleep(.05)


async def frames(client):
    scene = active = None
    while True:
        row = (await client.receive()).split()
        tick = int(row[1])
        if row[0] == "SCENE":
            scene = tick, int(row[2])
        elif row[0] == "ACTIVE":
            active = tick, int(row[2])
        elif row[0] == "WORLD":
            check(scene and active and scene[0] == active[0] == tick, "Incomplete story frame")
            yield tick, client.level, scene[1], active[1]


async def play(port, resume):
    clients, tasks = [], []

    async def connect():
        client = await join(port, len(clients) + 1)
        clients.append(client)
        tasks.append(asyncio.create_task(heartbeat(client)))
        return frames(client)

    try:
        solo = await connect()
        if resume:
            tick, level, _, active = await solo.__anext__()
            check(level == "Jail_20" and active == 1, "Saved visit did not restart solo")
            print("Resumed", level, "at", tick, flush=True)
            return
        votes = {}
        async for tick, level, token, active in solo:
            check(active == 1, "Solo play waited for a second seat")
            if token and level not in votes:
                votes[level] = tick, token
            if level in votes and tick == votes[level][0] + 100 and token:
                clients[0].writer.write(f"SKIP {tick} {token}\n".encode())
                print("Solo skip", level, tick, flush=True)
            if level == "Jail_20" and level in votes and not token:
                check(list(votes) == ["Jail_10", "Jail_20"], "Missing opening scene")
                print("Solo control returned at", tick, flush=True)
                break
        guest = await connect()
        async def paired(stream):
            async for t, name, _, mask in stream:
                check(name == "Jail_20", "Late guest loaded a different level")
                if mask == 3:
                    return t
        both = await asyncio.gather(paired(solo), paired(guest))
        print("P1 and late P2 active", both, flush=True)
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(client.leave() for client in clients))


async def exercise(folder, evidence, phase):
    stop, save = folder / (phase + ".stop"), folder / "story.json"
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("OSO_", "R2_REGRESS_")) and k != "RAYMAN2_USER_DIR"}
    env.update(TEMP=str(folder), TMP=str(folder), TMPDIR=str(folder))
    log = evidence / (phase + ".log")
    with log.open("wb") as stream:
        proc = await asyncio.create_subprocess_exec(
            sys.executable, "-B", "-m", "net.menu_server", "--ip", LOCAL, "--port", "0",
            "--campaign", str(save), "--stop-file", str(stop), "--compat", CODE,
            cwd=host.ROOT, env=env, stdin=subprocess.DEVNULL, stdout=stream, stderr=stream,
            creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        async def ready():
            while proc.returncode is None:
                match = re.search(rb"^READY (\d+)\r?$", log.read_bytes(), re.M)
                if match:
                    return int(match[1])
                await asyncio.sleep(.05)
            raise RuntimeError(f"Exited before READY. See {log}")
        port = await asyncio.wait_for(ready(), 15)
        if phase != "cancel":
            # The opening at Jail_20 can run for over 5,000 ticks even
            # when the engine has accepted the vote. Check the native log.
            await asyncio.wait_for(play(port, phase == "resume"), 220)
        if phase == "play":
            applied, = folder.glob("oso-*/skip-applied.txt")
            rows = applied.read_text().splitlines()
            check([line.split()[2:] for line in rows] == [["Jail_10", "1"], ["Jail_20", "1"]],
                  "Missing solo vote in native engine")
            print("Native votes", rows, flush=True)
    finally:
        stop.touch()
        check(await asyncio.wait_for(proc.wait(), 30) == 0, f"Failed stop. See {log}")
    if phase == "cancel":
        check("Starting " not in log.read_text(), "Started a game before first join")
    else:
        with host.campaign_writer(save):
            report = host.recovery_report(save)
        check(report["revision"] == 2 and report["level"] == "Jail_20", "Lost campaign")
        print("Saved", report, flush=True)


async def main():
    evidence = Path(tempfile.mkdtemp(prefix="parallel-network-menu-", dir=host.ROOT / "buildlogs"))
    print("Menu host evidence", evidence, flush=True)
    with tempfile.TemporaryDirectory(prefix="oso-menu-live-") as work:
        for phase in ("cancel", "play", "resume"):
            await exercise(Path(work), evidence, phase)
    print("PASS menu story host", flush=True)


if __name__ == "__main__":
    asyncio.run(main())
