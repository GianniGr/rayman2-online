"""Drive the native Windows menu via DirectInput script with a local handshake stub.
Usage from the kit: python -B menu/test_menu.py CHECKOUT [see --help for cases]
Use a private null-renderer test build only. This does not test world replication.
"""
import argparse
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading


HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    modes = parser.add_mutually_exclusive_group()
    for mode in ("full", "cancel", "invalid", "options", "profile", "pause", "disconnect", "drop", "online", "waiting", "campaign"):
        modes.add_argument("--" + mode, action="store_true")
    args = parser.parse_args()
    root = args.checkout.resolve(strict=True)
    game = root / "build" / "Release" / "Rayman2.exe"
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env["R2_REGRESS_ADVSET"] = "1"
    connected = threading.Event()
    done = threading.Event()
    with socket.socket() as listener, tempfile.TemporaryDirectory(dir=str(HERE)) as tmp:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(.1)
        port = listener.getsockname()[1]
        script = (HERE / "join.txt").read_text()
        digits = "65536" if args.invalid else str(port)
        for i in range(5):
            key = "0x%02X" % ("1234567890".index(digits[i]) + 2) if i < len(digits) else ""
            frame = 720 + 10 * i
            script = "\n".join((f"{frame} {frame + 2} {key}" if key else "")
                               if row.startswith(str(frame) + " ") else row for row in script.splitlines())
        if args.cancel:
            script += "\n940 945 ESC"
        if args.options:
            # Back to Join Game on the root, down to Port Options and back.
            script = script.replace("800 805 DOWN\n850 855 ENTER",
                                    "800 805 ESC\n865 870 DOWN\n905 910 DOWN\n960 965 ENTER\n1080 1085 ESC")
        # Enter the pause menu during gameplay instead of the frontend.
        if args.pause:
            script = script.replace("120 125 ENTER", "120 125 ESC")
        if args.profile:
            script = script.replace("850 855 ENTER", """850 855 DOWN
900 905 DOWN
935 937 LSHIFT,0x1E
950 952 0x30
965 967 0x0C
980 982 0x03
995 997 LSHIFT,0x0C
1010 1012 0x2E
1030 1035 ENTER
1080 1085 DOWN
1130 1135 ENTER""")
        online = args.disconnect or args.drop or args.online
        if online:
            script += """
1060 1065 ESC
1160 1165 DOWN
1200 1205 DOWN
1300 1305 ENTER
1420 1425 DOWN
1470 1475 DOWN"""
            if args.disconnect:
                script += "\n1540 1545 ENTER"
            if args.online:
                script += """
1510 1515 DOWN
1550 1555 DOWN
1590 1593 LSHIFT,0x1E
1600 1603 0x30
1610 1613 0x03
1630 1635 ENTER
1670 1675 DOWN
1710 1715 ENTER"""
        keys, out = Path(tmp) / "keys.txt", Path(tmp) / "run.log"
        trace = Path(tmp) / "trace.log"
        env["OSO_MENU_TRACE"] = str(trace)
        profile = Path(tmp) / "profile.txt"
        env["OSO_PROFILE"] = str(profile)
        keys.write_text(script + "\n")

        echoed = threading.Event()
        def campaign(conn):
            # Use two real level loads with fixture state. Confirm a repeat
            # notification does not continuously restart the current level.
            def send(tick, level, dead=0):
                conn.sendall((f"LEVEL {tick} {level}\nLIFE {tick} {dead} 0\n"
                              f"STATE {tick} 26 -445 -101.6 1 27 -445 -101.6\n"
                              f"WORLD {tick} 12 12 0 0\n").encode("ascii"))

            def observed(file, text):
                while not done.wait(.01):
                    try:
                        if text in file.read_text():
                            return True
                    except (FileNotFoundError, PermissionError):
                        pass
                return False

            conn.sendall(b"ID 1\nROSTER 3\n")
            send(1, "Morb_10")
            if not observed(out, " mode=9 lvl=Morb_10 "):
                return
            send(2, "Morb_10", 3)
            send(3, "Morb_10")
            if not observed(trace, " team-restart "):
                return
            send(4, "Morb_00")
            if observed(out, " mode=9 lvl=Morb_00 "):
                send(5, "Morb_00")
            done.wait(40)

        def handshake():
            while not done.is_set():
                try:
                    conn, _ = listener.accept()
                except socket.timeout:
                    continue
                with conn:
                    connected.set()
                    if args.campaign:
                        campaign(conn)
                        return
                    if args.waiting:
                        conn.sendall(b"ID 1\n")
                    elif not args.cancel:
                        seat = b"ID 2\n" if args.drop else b"ID 1\n"
                        conn.sendall(b"FULL\n" if args.full else seat + b"ROSTER 3\nNAME 1 Alice\nNAME 2 Bob\n"
                                     b"STATE 1 26 -445 -101.6 1 27 -445 -101.6\nWORLD 1 12 12 0 0\n")
                    if args.online:
                        conn.settimeout(.1)
                        received = b""
                        while not done.is_set():
                            try:
                                got = conn.recv(512)
                            except socket.timeout:
                                continue
                            if not got:
                                return
                            received += got
                            if b"NAME Ab2\n" in received:
                                conn.sendall(b"NAME 1 Ab2\nROSTER 1\n")
                                echoed.set()
                                break
                    if args.drop:
                        while not done.wait(.01):
                            if trace.exists() and "P2 - BOB" in trace.read_text():
                                return
                    done.wait(40)
                    return

        task = threading.Thread(target=handshake, daemon=True)
        task.start()
        try:
            run = subprocess.run([sys.executable, "-B", str(HERE.parent / "runtime.py"),
                                  str(root), str(game), str(out), "--dx6", "--level", "Morb_00" if args.pause else "-",
                                  "--input", str(keys), "--frames", "1800" if online or args.campaign else "1200", "--timeout", "30",
                                  "--ini", "LanguageChosen=0"], env=env)
        finally:
            done.set()
            task.join(2)
        lines = out.read_text().splitlines() if out.exists() else []
        events = trace.read_text() if trace.exists() else ""
        print(events[-1000:])
        action = "Options" if args.options else "Name" if args.profile else "Join"
        checks = [" OSO:JoinGame ", " join-title ", f"OSO:{action} 127.0.0.1 {digits} ",
                  " edit 127.0.0.1 28772 "]
        if " OSO:HostGame " in events or " edit " not in events.partition(" OSO:JoinGame ")[2]:
            raise AssertionError("Expected Join Game before editing the destination")
        if args.cancel:
            checks.append("OSO:Back")
        if args.invalid:
            checks.append("PORT 1 TO 65535")
        if args.full:
            checks.append("SERVER FULL")
        if args.waiting:
            checks.append("WAITING FOR HOST")
        if args.profile:
            checks += ["DISPLAY NAME - AB-2_C", "labels-off"]
            if profile.read_text().splitlines() != ["Ab-2_c", "0"]:
                raise AssertionError(profile.read_text())
        if args.drop:
            checks += ["P1 - ALICE ", "P2 - BOB - YOU"]
        elif online:
            checks += ["P1 - ALICE - YOU", "P2 - BOB"]
        if args.online:
            checks += ["P1 - AB2 - YOU", "P2 - EMPTY", "labels-off"]
            if not echoed.is_set() or profile.read_text().splitlines() != ["Ab2", "0"]:
                raise AssertionError("Online profile was not sent or persisted")
        if args.disconnect or args.drop:
            checks += ["disconnect", "offline"]
            if events.count(" disconnect ") != 1 or " lvl=Menu " not in lines[-1]:
                raise AssertionError("Expected a single return to Menu")
        if args.options:
            checks.append("OSO:Refresh4")
            if " title " not in events.partition("OSO:Options")[2]:
                raise AssertionError("Port Options did not return to Multiplayer")
        offline = args.full or args.cancel or args.invalid or args.options or args.profile or args.waiting
        if not offline:
            checks.append("start-session")
        if args.campaign:
            order = [line.split()[1] for line in events.splitlines()
                     if len(line.split()) > 1 and line.split()[1] in
                     ("start-session", "Morb_10", "team-restart", "campaign-level", "Morb_00")]
            if order != ["start-session", "Morb_10", "team-restart", "Morb_10", "campaign-level", "Morb_00"]:
                raise AssertionError(f"Unexpected campaign loads: {order}")
            if " lvl=Morb_00 " not in lines[-1]:
                raise AssertionError("Campaign did not finish in the announced level")
        if args.pause:
            # The harness logs playing frames. Verify the level clock restarts on join.
            ticks = [next(t for t in s.split() if t.startswith("tmr.trame="))
                     for s in lines if " mode=9 lvl=Morb_00 " in s]
            if len(ticks) < 1100 or ticks[:4] != next(
                    (ticks[i:i+4] for i in range(840, 1010) if ticks[i] == ticks[0]), []):
                raise AssertionError("Pause menu handshake did not reload Morb_00")
        for token in checks:
            if token not in events:
                raise AssertionError(f"Missing native menu event {token!r}")
        menu = sum(" mode=9 lvl=Menu " in s for s in lines)
        play = sum(" mode=9 lvl=Morb_00 " in s for s in lines)
        print(f"port={port} connected={connected.is_set()} menu_frames={menu} play_frames={play}")
        return int(run.returncode != 0 or (not args.pause and menu < 800) or len(lines) < 1200
                   or connected.is_set() == (args.invalid or args.options or args.profile)
                   or bool(play) == offline)


if __name__ == "__main__":
    sys.exit(main())
