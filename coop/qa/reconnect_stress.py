"""Loopback reconnect drill using the production relay, simulated native frames and virtual lease time.

Run from the kit with python -B -m qa.reconnect_stress --rounds 12.
Only socket ownership and input authority are measured. No game or user files are opened.
"""
import argparse
import asyncio
from contextlib import redirect_stdout, suppress
from io import StringIO
from itertools import permutations
import json
import os
from pathlib import Path
from types import SimpleNamespace
import tempfile
from unittest.mock import patch

from net import server
from net.client import Client


class Failure(RuntimeError):
    """Keep diagnostics numeric and stage-specific. Never include a ticket or raw wire row."""
    def __init__(self, stage, cause, seat=None):
        self.details = dict(stage=stage, cause=cause, seat=seat)
        super().__init__(f"{stage} / P{seat or '-'} / {cause}")


class Drill:
    def __init__(self, folder, a, b):
        self.root, self.a, self.b = folder, a, b
        self.stage = "initial admission"
        self.now = 100.
        self.peers, self.held, self.players, self.sockets = {}, {}, {}, []
        self.route = SimpleNamespace(first=1, record=b"LEVEL 1 Morb_00\n",
                                     observe=lambda *_: None)
        self.count = 0

    def update(self, peers, held, ready, paused, now):
        # Observe the public operator status callback without reading the proofs.
        self.peers = {s:p.lease.generation for s,p in peers.items()}
        self.controls = {s:(p.received,p.seq,p.mask,p.paused) for s,p in peers.items()}
        self.held = {s:v[0] for s,v in held.items()}

    def require(self, ok, reason, seat=None):
        if not ok:
            raise Failure(self.stage, reason, seat)
        self.count += 1

    async def until(self, condition, reason, seat=None):
        end = asyncio.get_running_loop().time() + 3
        while True:
            if self.host.done():
                raise Failure(self.stage, "relay stopped unexpectedly", seat)
            with suppress(FileNotFoundError, PermissionError):
                if condition():
                    self.count += 1
                    return
            if asyncio.get_running_loop().time() >= end:
                raise Failure(self.stage,reason,seat)
            await asyncio.sleep(.005)

    async def file(self, name, values, reason, seat=None):
        expected = (" ".join(map(str,values))+"\n").encode()
        await self.until(lambda: (self.root/name).read_bytes() == expected, reason, seat)

    async def mailbox(self, seat, *expected):
        await self.file(f"input{seat}.txt", expected, f"mailbox expected {expected}", seat)

    async def connect(self, seat, token=None):
        client = await Client.connect(self.address, claim=True, resume=token)
        self.sockets.append(client)
        self.require(client.slot == seat, "wrong actor assigned", seat)
        self.players[seat] = client
        return client

    async def refuse(self, token=None):
        try:
            client = await Client.connect(self.address, claim=True, resume=token)
        except ConnectionRefusedError:
            self.count += 1
            return
        self.sockets.append(client)
        raise Failure(self.stage, "stale proof or occupied seat admitted", client.slot)

    async def subscribe(self, client, stale=False):
        client.writer.write(b"TIMED\nSAMPLES\nJUMPEDGES\nKEYS\nACTIVE\nBASELINE\n")
        await self.command(client.slot, 1, 16 if stale else 0, 1 if stale else 0)
        self.require(await self.read(client) == b"TIMED 1\n", "timed controls unavailable", client.slot)
        await self.mailbox(client.slot, 1, 0)

    async def command(self, seat, seq, mask, tick):
        writer = self.players[seat].writer
        writer.write(f"INPUTT {seq} {mask} {tick}\n".encode())
        await writer.drain()

    async def read(self, client):
        try:
            data = await asyncio.wait_for(client.reader.readline(), 2)
        except asyncio.TimeoutError:
            raise Failure(self.stage, "frame delivery timed out", client.slot) from None
        self.require(data, "unexpected link closure", client.slot)
        return data

    async def frame(self, tick, receipts=None, owners=(1,2,3,4), active=15):
        receipts = receipts or {}
        samples, masks = [], []
        for seat in range(1,5):
            owner, seq, mask = receipts.get(seat,(0,0,0))
            samples.extend([owner,seq])
            masks.append(mask)
        with (self.root/"world.txt").open("a", encoding="ascii", newline="\n") as out:
            for name, fields in (("OWNERS",owners), ("SAMPLES",samples), ("KEYS",masks),
                                 ("STATE",(1,2,3,1,4,5,6)), ("WORLD",(4,5,0,0))):
                print(name,tick,*fields,file=out)
        for seat, client in self.players.items():
            rows = {}
            for _ in range(8):
                parts = (await self.read(client)).split()
                if parts[0] == b"LEVEL":
                    self.require(parts == self.route.record.split(), "retired map replayed", seat)
                else:
                    self.require(int(parts[1]) == tick, "frame from retired map", seat)
                rows[parts[0]] = parts[2:]
                if parts[0] == b"WORLD":
                    break
            self.require({b"STATE",b"WORLD",b"ACTIVE",b"SAMPLE",b"KEYS"} <= rows.keys(),
                         "missing state, identity or input channel", seat)
            self.require(int(rows[b"ACTIVE"][0]) == active, "stale actor became active", seat)
            old_generation, seq, _ = receipts.get(seat,(0,0,0))
            expected = seq if old_generation == self.peers[seat] else 0
            self.require(int(rows[b"SAMPLE"][0]) == expected, "wrong lease acknowledged", seat)

    async def drop(self, seat):
        client = self.players.pop(seat)
        # A partial line belonged to this socket. Its prefix cannot continue on the next one.
        client.writer.write(b"INPUTT 999 16 ")
        await client.writer.drain()
        await client.close()
        await self.until(lambda: seat in self.held, "reservation missing", seat)
        await self.mailbox(seat,0,0)
        return client.token

    async def lose_rotation(self, token):
        reader, writer = await asyncio.open_connection("127.0.0.1", self.port)
        try:
            writer.write(b"RESUME "+token+b"\n")
            await writer.drain()
            greeting = await asyncio.wait_for(reader.readline(),2)
            self.require(greeting == f"ID {self.a}\n".encode(), "rotation lost seat", self.a)
            await self.until(lambda: self.a in self.peers, "rotation not admitted", self.a)
            # Cut before the client acknowledges the rotated ticket.
        finally:
            writer.close()
            with suppress(ConnectionError):
                await writer.wait_closed()
        await self.until(lambda: self.a in self.held, "rotation lost reservation", self.a)

    async def exercise(self):
        a,b = self.a,self.b
        for seat in range(1,5):
            await self.subscribe(await self.connect(seat))
        await self.file("presence.txt",(15,1,2,3,4),"initial roster incomplete")
        await self.frame(1)
        for seat in (a,b):
            await self.command(seat,2,4,1)
            await self.mailbox(seat,2,4,seat)
        self.stage = "two simultaneous reservations"
        old_a, old_b = await self.drop(a), await self.drop(b)
        original = self.held[a]
        self.require(original == self.now + 8, "wrong lease duration", a)
        await self.file("presence.txt",(15 ^ (1<<(a-1)) ^ (1<<(b-1)),1,2,3,4),
                        "reservation changed native identity")
        await self.refuse()
        self.stage = "lost rotation during map load"
        self.route.first, self.route.record = 2,b"LEVEL 2 Water_10\n"
        self.now += .6
        await self.lose_rotation(old_a)
        self.require(self.held[a] == original, "lost acknowledgement renewed deadline", a)
        self.stage = "reverse join and competing resume"
        await self.subscribe(await self.connect(b,old_b), stale=True)
        attempts = await asyncio.gather(*(Client.connect(self.address,resume=old_a) for _ in range(2)),
                                        return_exceptions=True)
        accepted = [item for item in attempts if isinstance(item,Client)]
        self.sockets.extend(accepted)
        self.require(len(accepted)==1 and sum(isinstance(x,ConnectionRefusedError) for x in attempts)==1,
                     "expected exactly one winning resume", a)
        recovered, = accepted
        self.require(recovered.slot==a and recovered.token!=old_a, "bad ticket rotation", a)
        self.players[a] = recovered
        await self.subscribe(recovered,stale=True)
        await self.file("presence.txt",(15,1,2,3,4),"resume changed native identities")
        self.stage = "retired input and receipt isolation"
        await self.frame(2,{a:(a,2,0),b:(b,2,0)})
        generations = dict(self.peers)
        for seat in (a,b):
            self.require(generations[seat]!=seat,"lease not rotated",seat)
            await self.command(seat,2,32768,1)
            await self.mailbox(seat,2,0)
            await self.command(seat,3,8,2)
            await self.mailbox(seat,3,8,generations[seat])
        # Same input number and mask as a genuine new send. Only the lease
        # distinguishes delayed acknowledgements from the retired channel.
        await self.frame(3,{s:(s,3,8) for s in (a,b)})
        await self.frame(4,{s:(generations[s],3,8) for s in (a,b)})
        self.stage = "focus-neutral heartbeat and delayed old packet"
        for seat in (a,b):
            await self.command(seat,4,0,4)
            await self.mailbox(seat,4,0,generations[seat])
            await self.until(lambda: self.controls[seat][1:] == (4,0,False),
                             "focus-neutral release not applied",seat)
            received = self.controls[seat][0]
            await self.command(seat,3,8,2)   # delayed duplicate
            await self.until(lambda: self.controls[seat][0] > received,
                             "delayed duplicate not processed",seat)
            self.require(self.controls[seat][1:] == (4,0,False),"duplicate revived control",seat)
            await self.mailbox(seat,4,0,generations[seat])
            await self.command(seat,5,16,1)  # newer sequence, retired map
            await self.mailbox(seat,5,0)
        await self.file("paused.txt",(0,),"stale pause survived transfer")
        self.stage = "silent input channel"
        for seat in (a,b):
            await self.command(seat,6,1,4)
            await self.mailbox(seat,6,1,generations[seat])
        self.now += .40
        for seat in (a,b):
            await self.mailbox(seat,0,0)
            self.require(self.peers.get(seat)==generations[seat],
                         "input silence lost the lease",seat)
            await self.command(seat,7,0,4)
            await self.mailbox(seat,7,0,generations[seat])
        self.stage = "voluntary release and replacement"
        prior = self.players.pop(b)
        prior_token = prior.token
        await prior.leave()
        await self.until(lambda: b not in self.peers and b not in self.held,"LEAVE did not free seat",b)
        await self.refuse(prior_token)
        await self.refuse(old_b)
        replacement = await self.connect(b)
        replacement.writer.write(b"TIMED\nSAMPLES\nKEYS\nACTIVE\nINPUTT 1 0 0\n")
        self.require(await self.read(replacement)==b"TIMED 1\n","missing negotiation",b)
        await self.mailbox(b,1,0)
        await self.frame(5,active=15^(1<<(b-1)))
        self.stage = "expiry and fresh admission"
        stale = await self.drop(a)
        deadline = self.held[a]
        await self.refuse(old_a)
        for seq, advance in enumerate((3.,3.,1.99),10):
            self.now += advance
            for seat in self.players:
                await self.command(seat,seq,0,0)
                await self.mailbox(seat,seq,0)
        await self.refuse()
        self.require(a in self.held, "seat lost before eight seconds",a)
        self.now = deadline
        await self.until(lambda: a not in self.held, "expired seat still reserved",a)
        await self.refuse(stale)
        newcomer = await self.connect(a)
        newcomer.writer.write(b"TIMED\nSAMPLES\nKEYS\nACTIVE\nINPUTT 1 0 0\n")
        self.require(await self.read(newcomer)==b"TIMED 1\n","missing negotiation",a)
        await self.mailbox(a,1,0)
        identities = [self.peers[s] if s in (a,b) else s for s in range(1,5)]
        await self.file("presence.txt",(15,*identities),"replacement inherited former identity")
        await self.frame(6,owners=identities)
        return dict(disconnected=[a,b], resumed=[b,a], checks=self.count,
                    hold_seconds=8, last_stage=self.stage)

    async def run(self):
        ready = asyncio.get_running_loop().create_future()
        with patch.object(server,"time",SimpleNamespace(monotonic=lambda:self.now)), \
             patch.dict(os.environ,OSO_INPUT_AUDIT=""), redirect_stdout(StringIO()):
            self.host = asyncio.create_task(server.serve(self.root,0,capacity=4,route=self.route,
                                                         ready=ready.set_result,status=self))
            try:
                self.port = await asyncio.wait_for(ready,3)
                self.address = f"127.0.0.1:{self.port}"
                return await self.exercise()
            except (OSError,ValueError,asyncio.TimeoutError) as error:
                raise Failure(self.stage,type(error).__name__) from None
            finally:
                await asyncio.gather(*(p.close() for p in self.sockets),return_exceptions=True)
                self.host.cancel()
                with suppress(asyncio.CancelledError):
                    await self.host


async def stress(rounds):
    if not 1 <= rounds <= 12:
        raise ValueError("Choose 1 to 12 ordered seat pairs")
    results=[]
    pairs=list(permutations((1,4,2,3),2))
    for a,b in pairs[:rounds]:
        with tempfile.TemporaryDirectory(prefix="oso-lease-") as directory:
            results.append(await Drill(Path(directory),a,b).run())
    return results


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--rounds",type=int,choices=range(1,13),default=12)
    try:
        print(json.dumps(asyncio.run(stress(cli.parse_args().rounds)),indent=2))
    except Failure as failure:
        print(json.dumps(failure.details))
        raise SystemExit(1)
