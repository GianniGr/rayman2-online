"""Private story host owned by the in-game Host Game supervisor."""
import argparse
import asyncio
from pathlib import Path
import subprocess
import sys

from . import host, server

# The private distribution places its launcher at the kit root.
if (host.ROOT / "launch.py").is_file():
    import launch
else:
    from private_kit import launch


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--campaign", required=True, type=Path)
    parser.add_argument("--ip", required=True)
    parser.add_argument("--port", required=True, type=int)
    parser.add_argument("--capacity", type=int, choices=(2,3,4), default=2)
    parser.add_argument("--stop-file", required=True, type=Path)
    parser.add_argument("--compat", required=True)
    args = parser.parse_args(argv)
    if not server.PACKAGE.fullmatch(args.compat):
        parser.error("Invalid host compatibility code")
    try:
        ip = launch.private_ip(args.ip, launch.radmin_ips() if args.ip.strip().startswith("26.") else ())
    except ValueError as exc:
        parser.error(str(exc))
    if not 0 <= args.port <= 65535:
        parser.error("Use a TCP port in 0..65535")
    if args.stop_file.resolve() == args.campaign.resolve():
        parser.error("Use a separate stop file")
    options = host.parse_args([
        "--story", "--players", "1", "--capacity", str(args.capacity),
        "--campaign", str(args.campaign), "--stop-file", str(args.stop_file),
        "--bind", ip, "--port", str(args.port),
    ])
    options.compatibility = args.compat
    options.local_first = True
    options.session_status = True
    return options


def main(argv=None):
    options = parse_args(argv)
    # A cancelled launch must not create a new campaign or open a socket.
    if options.stop_file.is_file():
        return
    # The production relay emits READY <port> only after a successful bind.
    asyncio.run(host.run(options))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
