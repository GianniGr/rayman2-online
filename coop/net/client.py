"""Diagnostic client. Supply IPv4[:port]. Keys in a focused Windows console: WASD, Space, F."""
import argparse
import asyncio
import ctypes
import sys
import re
from collections import deque

if __package__:
    from .protocol import MAX_LINE, MAX_SEQ, endpoint, frame_key
else:
    from protocol import MAX_LINE, MAX_SEQ, endpoint, frame_key

LEAVE_TIMEOUT = .35


class Client:
    """Use connect(), send(mask) at 20 Hz and receive() in a separate task."""
    @classmethod
    async def connect(cls, address, timeout=5, *, baseline=False, claim=False, resume=None):
        if resume is not None and (type(resume) is not bytes or
                                   not re.fullmatch(rb"[0-9a-f]{64}", resume)):
            raise ValueError("Invalid resume token")
        async def open_session():
            reader, writer = await asyncio.open_connection(*endpoint(address), limit=MAX_LINE)
            try:
                writer.write(b"JOIN\n" if resume is None else b"RESUME " + resume + b"\n")
                await writer.drain()
                line = await reader.readline()
                if line == b"FULL\n":
                    raise ConnectionRefusedError("All player slots are occupied")
                if not re.fullmatch(rb"ID [1-4]\n", line):
                    raise ValueError("Invalid server greeting")
                client = cls(reader, writer, int(line[3:4]))
                if claim and resume is None:
                    writer.write(b"CLAIM\n")
                    await writer.drain()
                if claim or resume is not None:
                    # Preserve any frame sent between the greeting and CLAIM.
                    for _ in range(64):
                        record = await reader.readline()
                        if not record or record == b"FULL\n":
                            raise ConnectionRefusedError("Seat recovery rejected")
                        token = re.fullmatch(rb"TOKEN ([0-9a-f]{64})\n", record)
                        if token:
                            client.token = token[1]
                            if resume is not None:
                                writer.write(b"ACK\n")
                            break
                        client.buffered.append(record)
                    else:
                        raise ValueError("Missing server token")
                if baseline:
                    writer.write(b"BASELINE\n")
                    await writer.drain()
                return client
            except BaseException:
                writer.close()
                raise
        return await asyncio.wait_for(open_session(), timeout)

    def __init__(self, reader, writer, slot):
        self.reader, self.writer, self.slot = reader, writer, slot
        self.seq = 0
        self.last = {}
        self.level = None
        self.level_request = None
        self.entry = None
        self.level_tick = 0
        self.paused = False
        self.buffered = deque()
        self._reading = asyncio.Lock()
        self.token = None

    async def reconnect(self, address, timeout=8):
        """Retry during rollover. Never issue controls to another seat."""
        await self.close()
        deadline = asyncio.get_running_loop().time() + timeout
        # Give the relay one poll interval to clear the old input file.
        await asyncio.sleep(.05)
        while True:
            remaining = deadline - asyncio.get_running_loop().time()
            if remaining <= 0:
                raise asyncio.TimeoutError("Reconnect deadline expired")
            try:
                fresh = await type(self).connect(address, min(2, remaining), baseline=True,
                                                 resume=self.token)
            except (OSError, asyncio.TimeoutError):
                await asyncio.sleep(min(.2, remaining))
                continue
            if fresh.slot == self.slot:
                self.token = None
                return fresh
            await fresh.leave()
            raise ConnectionRefusedError("Original seat unavailable. Rejoin explicitly.")

    async def send(self, mask):
        if type(mask) is not int or not 0 <= mask <= 63:
            raise ValueError("Mask must be an integer in 0..63")
        await self._send("INPUT", mask)

    async def send_extended(self, mask):
        if type(mask) is not int or not 0 <= mask <= 65535:
            raise ValueError("Extended mask must be an integer in 0..65535")
        await self._send("INPUTX", mask)

    async def _send(self, command, mask):
        if self.writer.is_closing() or self.reader.at_eof():
            self.writer.close()
            raise ConnectionError("Server disconnected")
        if self.seq == MAX_SEQ:
            raise OverflowError("Reconnect before sequence wrap")
        self.seq += 1
        self.writer.write(f"{command} {self.seq} {mask}\n".encode("ascii"))
        await self.writer.drain()

    async def _line(self):
        async with self._reading:
            return self.buffered.popleft() if self.buffered else await self.reader.readline()

    async def receive(self):
        raw = await self._line()
        if raw.startswith(b"LEVEL "):
            match = re.fullmatch(rb"LEVEL ([0-9]{1,10}) ([A-Za-z0-9_]{1,15})"
                                 rb"((?: [0-9]{1,3}){3}(?: [0-9]{1,5} [0-9]{1,5})?)?\n", raw)
            if (not match or not self.level_tick < int(match[1]) <= 0xffffffff
                    or match[2].lower() == b"menu"):
                raise ValueError("Invalid level boundary")
            fields = tuple(map(int, (match[3] or b"").split()))
            if any(v > 255 for v in fields[:3]) or any(v > 65535 for v in fields[3:]):
                raise ValueError("Invalid level entry")
            self.level_tick = int(match[1])
            self.level = match[2].decode("ascii")
            self.entry = fields or None
            self.level_request = self.level + "".join(f"${v}" for v in fields[3:])
            raw = await self._line()
        if not raw:
            # The relay sent its FIN and is still draining controls. Close
            # our half immediately, before the next heartbeat reaches WinSock.
            self.writer.close()
            raise EOFError("Server disconnected")
        if raw in (b"PAUSE 0\n", b"PAUSE 1\n"):
            self.paused = raw == b"PAUSE 1\n"
            return raw[:-1].decode("ascii")
        key = frame_key(raw)
        if not key or key[1] <= self.last.get(key[0], 0):
            raise ValueError("Invalid or stale snapshot")
        self.last[key[0]] = key[1]
        return raw.rstrip(b"\r\n").decode("ascii")

    async def leave(self):
        """Request voluntary release. Only an explicit LEAVE frees a claimed slot early."""
        async def finish():
            # drain() only confirms local buffering. Closing with unread host
            # snapshots can reset the connection before the relay sees LEAVE.
            await self.writer.drain()
            async with self._reading:
                while not self.reader.at_eof():
                    try:
                        if not await self.reader.read(16384):
                            break
                    except RuntimeError as err:
                        # Some diagnostic peers consume reader directly. Let
                        # that task drain to FIN without stealing its waiter.
                        if "another coroutine" not in str(err):
                            raise
                        await asyncio.sleep(.01)

        self.token = None
        try:
            if not self.writer.is_closing():
                self.writer.write(b"LEAVE\n")
                try:
                    await asyncio.wait_for(finish(), LEAVE_TIMEOUT)
                except (asyncio.TimeoutError, ConnectionError):
                    # A lost connection still follows the server's ordinary
                    # reservation rules. Never delay cleanup indefinitely.
                    pass
        finally:
            await self.close()

    async def close(self):
        self.writer.close()
        try:
            await self.writer.wait_closed()
        except ConnectionError:
            pass


def keyboard_mask():
    import msvcrt
    user = ctypes.windll.user32
    console = ctypes.windll.kernel32.GetConsoleWindow()
    keys = "WSAD F"
    if user.IsWindowVisible(console):
        if user.GetForegroundWindow() != console:
            return 0
        return sum(1 << i for i, key in enumerate(keys)
                   if user.GetAsyncKeyState(ord(key)) & 0x8000)
    # Windows Terminal supplies key events instead of a visible console window.
    mask = 0
    while msvcrt.kbhit():
        key = msvcrt.getwch()
        if key in ("\x00", "\xe0"):
            msvcrt.getwch()
        elif key.upper() in keys:
            mask |= 1 << keys.index(key.upper())
    return mask


async def run(address, mask, reconnect=False):
    client = await Client.connect(address, baseline=reconnect, claim=reconnect)
    print("ID", client.slot, flush=True)

    async def controls():
        while True:
            await client.send(keyboard_mask() if mask is None else mask)
            await asyncio.sleep(.05)

    async def display():
        while True:
            print(await client.receive(), flush=True)

    while True:
        tasks = [asyncio.create_task(fn()) for fn in (controls, display)]
        try:
            await asyncio.gather(*tasks)
        except (ConnectionError, EOFError):
            if not reconnect:
                raise
        finally:
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)
            await client.close()
        client = await client.reconnect(address)
        print("Rejoined", client.slot, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("address", nargs="?", default="127.0.0.1")
    parser.add_argument("--reconnect", action="store_true",
                        help="Retry disconnects for eight seconds and require the original seat.")
    parser.add_argument("--mask", type=int, choices=range(64), metavar="N",
                        help="Fixed test mask, 1 up 2 down 4 left 8 right 16 jump 32 fire")
    args = parser.parse_args()
    if args.mask is None and sys.platform != "win32":
        parser.error("Use --mask outside Windows")
    try:
        endpoint(args.address)
    except ValueError as exc:
        parser.error(str(exc))
    try:
        asyncio.run(run(args.address, args.mask, args.reconnect))
    except KeyboardInterrupt:
        pass
    except (OSError, EOFError, ValueError, asyncio.TimeoutError) as exc:
        sys.exit(str(exc) or "Connection timed out")
