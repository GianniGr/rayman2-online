"""Run net/host.py with two stock Python clients and inspect the first playable ticks."""
import asyncio
import hashlib
from pathlib import Path
import sys

from live import ROOT, parse, require

sys.path.insert(0, str(ROOT))
from net.client import Client


async def watch(client):
    async def controls():
        while True:
            await client.send(0)
            await asyncio.sleep(.05)

    task = asyncio.create_task(controls())
    rows = []
    try:
        while True:
            rows.append(await client.receive())
    except EOFError:
        return rows
    finally:
        task.cancel()
        await asyncio.gather(task, return_exceptions=True)


async def main():
    host = await asyncio.create_subprocess_exec(
        sys.executable, "-B", str(ROOT / "net/host.py"), "--port", "0",
        "--frames", "120", "--players", "2", stdout=asyncio.subprocess.PIPE)
    clients, tasks = [], []
    try:
        while True:
            line = await asyncio.wait_for(host.stdout.readline(), 10)
            require(line, "Missing server greeting")
            if line.startswith(b"READY "):
                address = "127.0.0.1:" + line.split()[1].decode("ascii")
                break
        for expected in [1, 2]:
            client = await Client.connect(address)
            clients.append(client)
            require(client.slot == expected, "Unexpected seat assignment")
            tasks.append(asyncio.create_task(watch(client)))
            if expected == 1:
                await asyncio.sleep(.3)
                require(not client.last and host.returncode is None,
                        "Session started or terminated before player two")
        output = await asyncio.wait_for(host.stdout.read(), 80)
        require(await host.wait() == 0 and b"Session complete" in output,
                f"Host failed {output!r}")
        a, b = await asyncio.wait_for(asyncio.gather(*tasks), 5)
        require(a == b, "Clients did not receive identical records")
        raw = ("\n".join(a) + "\n").encode()
        states, worlds = parse(raw)
        require(len(states) >= 120 and states[len(states)][1] is not None
                and any(w[3] for w in worlds.values()), "Missing second actor or world")
        print("PASS host.py two stock clients", len(states), "STATE + WORLD pairs,",
              "sha256", hashlib.sha256(raw).hexdigest())
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for client in clients:
            await client.close()
        if host.returncode is None:
            host.terminate()
            await host.wait()


if __name__ == "__main__":
    asyncio.run(main())
