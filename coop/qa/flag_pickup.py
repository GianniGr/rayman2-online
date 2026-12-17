"""Loopback-only host for pickup and barrel tests."""
import asyncio
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from net import host


async def run(logs, stop, campaign, level="Water_10"):
    if level not in ("Water_10","Cask_30"):
        raise ValueError(level)
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=2, capacity=2,
                           level=level, campaign=campaign, trace_dir=logs,
                           frames=1350, record_world=True, pause_budget=0)
    closed = asyncio.Event()
    monitor = asyncio.create_task(host.watch_stop(stop, closed))
    try:
        with tempfile.TemporaryDirectory(prefix="flag-pickup-") as work:
            folder = Path(work)
            # session() touches this private regression input without
            # truncating it. Add the normal walking route to idle peer inputs.
            script = ROOT / "patched" / "tools" / "regress" / "play.txt"
            controls = b"375 379 SPACE\n" if level=="Cask_30" else script.read_bytes()
            (folder / "empty.txt").write_bytes(controls)
            await host.session(folder, args, closed)
    finally:
        monitor.cancel()
        await asyncio.gather(monitor, return_exceptions=True)


if __name__ == "__main__":
    asyncio.run(run(*map(Path, sys.argv[1:4]), *sys.argv[4:]))
