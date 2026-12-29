"""Two-to-four-player Windows playtest launcher. Everything writable stays private."""
import argparse
import errno
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import stat
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
MOD_VERSION = "v0.5.0"
NETWORKS = tuple(map(ipaddress.ip_network, ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16",
                                            "100.64.0.0/10", "127.0.0.1/32")))


def adapter_ips():
    # Enumerate this PC's adapters locally. Hostname resolution often omits
    # virtual interfaces, and may query DNS. Only accept 26/8 on Radmin.
    command = """
    foreach ($nic in [System.Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
        if ($nic.OperationalStatus -eq 'Up') {
            foreach ($ip in $nic.GetIPProperties().UnicastAddresses) {
                if ($ip.Address.AddressFamily -eq 'InterNetwork') {
                    $value = $ip.Address.IPAddressToString
                    if ($value -notlike '26.*' -or
                        $nic.Description -like 'Famatech Radmin VPN Ethernet Adapter*') { $value }
                }
            }
        }
    }
    """
    try:
        exe = Path(os.environ["SystemRoot"])/"System32/WindowsPowerShell/v1.0/powershell.exe"
        found = subprocess.run([str(exe), "-NoProfile", "-NonInteractive", "-Command", command],
                               capture_output=True, timeout=8, check=True,
                               creationflags=subprocess.CREATE_NO_WINDOW)
        addresses = {ipaddress.IPv4Address(line.strip()) for line in found.stdout.decode("ascii").splitlines()
                     if line.strip()}
    except (OSError, KeyError, ValueError, subprocess.SubprocessError):
        return set(), set()
    lan = {str(ip) for ip in addresses if not ip.is_loopback and any(ip in n for n in NETWORKS)}
    return lan, {str(ip) for ip in addresses if str(ip).startswith("26.")}


def radmin_ips():
    return adapter_ips()[1]


def private_ip(value, radmin=()):
    value = value.strip()
    try:
        address = ipaddress.IPv4Address(value)
    except ValueError:
        raise ValueError("Enter only the host PC's IPv4 address. Set a custom port separately with --port.") from None
    if str(address) != value:
        raise ValueError("Enter four decimal IPv4 numbers without leading zeros.")
    if value.startswith("26."):
        if value not in radmin:
            raise ValueError("No matching active Radmin VPN address on this PC. Check the VPN adapter "
                             "and join the same Radmin network as your friend.")
    elif not any(address in net for net in NETWORKS):
        raise ValueError("Choose this PC's private LAN or VPN IPv4 address.")
    return str(address)


def select_address(saved, override=None, choose=False):
    """Return one bind address and whether it is a first-run selection."""
    if override is not None:
        return private_ip(override, radmin_ips() if override.strip().startswith("26.") else ()), False
    if not choose and saved.exists():
        try:
            value = saved.read_text(encoding="ascii").strip()
            return private_ip(value, radmin_ips() if value.startswith("26.") else ()), False
        except (OSError, ValueError) as error:
            raise ValueError(f"Check server-ip.txt. {error} Use Server.cmd --choose-ip for this run.") from None
    lan, radmin = adapter_ips()
    options = sorted(lan) + sorted(radmin)
    print("Choose the host PC address on the network shared with your friend.")
    for number, ip in enumerate(options, 1):
        print(f"  {number}   {'Radmin VPN' if ip in radmin else 'LAN or VPN'}   {ip}")
    if not options:
        print("No private adapters listed. You can enter this PC's private IPv4 manually.")
    print("Enter alone selects 127.0.0.1 for two games on THIS PC ONLY.")
    try:
        value = input("Address number or private IPv4 > ").strip()
    except EOFError:
        raise ValueError("No address selected. Run Server.cmd --ip followed by the host IPv4.") from None
    if value.isascii() and value.isdigit():
        if len(value) > 4 or not 1 <= int(value) <= len(options):
            raise ValueError("Select one of the listed numbers or enter a full private IPv4 address.")
        value = options[int(value)-1]
    return private_ip(value or "127.0.0.1", radmin), not choose


def bind_message(error, ip, port):
    code = getattr(error, "winerror", None) or error.errno
    if code in (10048, errno.EADDRINUSE):
        return (f"TCP port {port} is already in use on {ip}. Check for another server window "
                "or use --port with a free port and enter that port on both clients.")
    if code in (10049, errno.EADDRNOTAVAIL):
        return (f"{ip} is unavailable on this PC. Check the host's network or VPN, then run "
                "Server.cmd --choose-ip to select its current address.")
    if code in (10013, errno.EACCES):
        return (f"Windows denied use of {ip} on TCP port {port}. Check the address and choose "
                "a different available port with --port.")
    return None


def story_copy_code(paths):
    """Compare complete Story inventories without publishing private file contents."""
    digest = hashlib.sha256()
    for path in sorted(paths, key=lambda p:p.name.casefold()):
        before = path.stat()
        file_hash = hashlib.sha256()
        with path.open("rb") as stream:
            for chunk in iter(lambda:stream.read(65536), b""):
                file_hash.update(chunk)
        after = path.stat()
        if (before.st_size,before.st_mtime_ns)!=(after.st_size,after.st_mtime_ns):
            raise ValueError("A save changed during the check. Stop the server and try again.")
        digest.update(path.name.encode("utf-8")+b"\0"+file_hash.digest())
    return digest.hexdigest()[:20]


def story_status(folder, *, check=False, external=False, capacity=2):
    """Report the host's actual recovery choice without entering the writer path."""
    from net import host
    folder = Path(os.path.abspath(folder))
    if str(folder).startswith(("\\\\", "//")):
        raise ValueError("Check a local copy of the complete coop-saves folder.")
    if os.name == "nt":
        from ctypes import windll
        if windll.kernel32.GetDriveTypeW(folder.anchor) == 4:
            raise ValueError("Choose a local coop-saves folder on this PC.")
    profile = folder/"story.json"
    if check:
        print("Read-only Story check. No server, setup or save changes.")
    if not check:
        print(f"Story party. 2 players required, {capacity} seats.")
    try:
        # A junction to another build would put that build's original save at risk.
        for part in reversed((folder,*folder.parents)):
            try:
                info = part.lstat()
            except FileNotFoundError:
                if external:
                    raise ValueError("Select the existing coop-saves folder from the other build.")
                break
            if (not stat.S_ISDIR(info.st_mode) or stat.S_ISLNK(info.st_mode)
                    or getattr(info,"st_file_attributes",0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
                raise ValueError("Choose a local folder without links or junctions.")
        files = []
        if folder.exists():
            for child in folder.iterdir():
                name = child.name.casefold()
                if not name.startswith("story.json") and name!="coop-saves":
                    continue
                if name=="coop-saves":
                    raise ValueError("Found a nested coop-saves folder. Check the original folder layout.")
                info = child.lstat()
                if (not stat.S_ISREG(info.st_mode) or stat.S_ISLNK(info.st_mode)
                        or getattr(info,"st_file_attributes",0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
                    raise ValueError("A Story save file is redirected or is not a regular file.")
                if name!="story.json.host.lock":
                    files.append(child)
        if not files:
            if external:
                raise ValueError("No Story save found in the selected folder.")
            print("No Story save found. Server.cmd --story starts at Jail_10." if check else
                  "New Story. Starting at Jail_10. Shared progress stays in coop-saves.")
            return
        report = host.recovery_report(profile)
        if check:
            code = story_copy_code(files)
    except (OSError,ValueError,TypeError,KeyError) as error:
        raise ValueError(f"Story check stopped. {error} Leave both copies intact. "
                         "With the server stopped, check the complete original coop-saves folder "
                         "using Server.cmd --recovery-check.") from None

    print(f"Saved Story. {report['level']}, visit {report['revision']}.")
    if report["campaign"]=="committed mirror":
        print("The main Story file is missing. The host can recover a verified copy on startup.")
    source = report["selected"]
    if report.get("completed"):
        print("Story complete. Shared progress is saved. Credits will not restart.")
    elif report["tick"] is not None:
        label = {"primary":"primary save", "backup":"backup save", "earned":"earned reserve"}[source]
        print(f"Checkpoint selected from the {label} at tick {report['tick']}.")
        print("The game will verify the checkpoint when both players join.")
    elif source=="entry":
        print("Resume at the map entrance with shared progress. No saved position.")
    else:
        print("Resume at the map start. No saved position or incoming progress file.")
        if report["revision"]>1:
            print("This may be an older map-only save or an incomplete copy. Check the original folder.")
    if report.get("entry")=="reserve":
        print("Incoming progress is available from the verified reserve.")
    if report["pending_ledger"]:
        print("A confirmed collectible update is waiting for the host to finish saving it.")
    if report["ledgers"]:
        print("Maps with recorded collectibles", report["ledgers"])
    if check:
        print(f"Private Story copy code {code} ({len(files)} files).")
        print("No files copied or repaired. This check cannot prove the folder is complete "
              "or that the game will accept the save.")
    else:
        print("Keep a backup of the entire coop-saves folder when changing builds.",flush=True)
    return report.get("completed", False)


def serve(args):
    import asyncio
    from net import host
    saved = ROOT/"server-ip.txt"
    ip, remember = select_address(saved, args.ip, args.choose_ip)
    mode = (["--story", "--campaign", str(ROOT/"coop-saves/story.json")] if args.story else
            ["--level", "Water_10", "--persistent"])
    if not args.story:
        print(f"Quick Play on Water_10. 2 players required, {args.capacity} seats. No campaign save.", flush=True)
    options = host.parse_args(mode + ["--capacity", str(args.capacity), "--bind", ip, "--port", str(args.port)])
    options.stop_file = args.stop_file
    options.session_status = True
    options.compatibility = args.compatibility
    bound = False

    def ready(port):
        nonlocal bound
        if remember and not bound:
            try:
                # Never overwrite a concurrent selection or a saved setting.
                with saved.open("x", encoding="ascii") as output:
                    output.write(ip+"\n")
                print("Saved the server address in server-ip.txt.")
            except FileExistsError:
                print("Keeping the existing server-ip.txt.")
            except OSError:
                print("Could not save this address. Select it again next time.")
        bound = True
        if ip == "127.0.0.1":
            print("THIS PC ONLY. For two PCs, stop with Ctrl+C and run Server.cmd --choose-ip.")
        print("Both players connect to" if args.capacity == 2 else "All players connect to", ip, "port", port, flush=True)
        print("Leave this server window open. On each PC run Play.cmd and open Multiplayer.")
        print("Connect the first two players within 90 seconds of each other. Ctrl+C stops the server.", flush=True)

    options.on_ready = ready
    try:
        asyncio.run(host.run(options))
    except OSError as error:
        message = bind_message(error, ip, args.port)
        if message and not bound:
            raise ValueError(message) from None
        raise


def setup(value):
    value = value.strip().strip('"')
    if not value or value.startswith(("\\\\", "//")):
        raise ValueError("Select the installed game on a local disk.")
    try:
        game = Path(value).resolve(strict=True)
    except OSError:
        raise ValueError("Installed game not found. Run Setup.cmd and select the installed game folder.") from None
    if game.is_file():
        game = game.parent
    if str(game).startswith("\\\\") or game == ROOT or ROOT in game.parents or game in ROOT.parents:
        raise ValueError("Keep the extracted folder separate from the installed game on a local disk.")
    for name in ("Rayman2.exe", "ubi.ini", "DLL/Snd_Cpa.ini", "Data/Game.dsb",
                 "Data/World/Levels/Fix.sna", "Data/World/Levels/Jail_10/Jail_10.sna",
                 "Data/World/Levels/Jail_20/Jail_20.sna", "Data/World/Levels/Water_10/Water_10.sna"):
        if not (game/name).is_file():
            raise ValueError("Check the installed PC game folder. Missing " + name)
    for tree in ("client", "patched"):
        path = ROOT/tree/"local.json"
        # Preserve unrelated fields and leave a configured installation alone.
        config = {}
        if path.is_file():
            try:
                previous = json.loads(path.read_text(encoding="utf-8-sig"))
                if isinstance(previous, dict):
                    config = previous
            except ValueError:
                pass
        location = str(game/"Rayman2.exe")
        if config.get("gog") != location:
            config["gog"] = location
            path.write_text(json.dumps(config), encoding="ascii")


def check_version(source):
    """The loaded version and the checksummed launcher must agree."""
    import ast
    import re
    number = r"(?:0|[1-9][0-9]*)"
    pattern = rf"v{number}\.{number}\.{number}(?:-dev\.{number})?"
    error = "Invalid mod version. Re-extract the original archive."
    if not isinstance(globals().get("MOD_VERSION"), str) or not re.fullmatch(pattern, MOD_VERSION):
        raise ValueError(error)
    try:
        tree = ast.parse(source)
    except (SyntaxError, ValueError):
        raise ValueError(error) from None
    writes = [node for node in ast.walk(tree) if isinstance(node, ast.Name)
              and node.id == "MOD_VERSION" and not isinstance(node.ctx, ast.Load)]
    if len(writes) != 1 or not any(isinstance(stmt, ast.Assign) and stmt.targets == writes
                                   and stmt.end_lineno == stmt.lineno and isinstance(stmt.value, ast.Constant)
                                   and stmt.value.value == MOD_VERSION for stmt in tree.body):
        raise ValueError(error)
    expected = b"MOD_VERSION" + b' = "' + MOD_VERSION.encode("ascii") + b'"'
    if source.splitlines()[writes[0].lineno - 1] != expected:
        raise ValueError(error)


def require_compatibility(root, code):
    """Recheck the local kit and installed data at direct Play and Host entry."""
    if root != ROOT or not code or code != check_game(check_files(report=False), report=False):
        raise ValueError("Missing or different local compatibility code. Start from the launcher.")


def check_files(*, report=True):
    try:
        raw = (ROOT/"checksums.json").read_bytes()
        files = json.loads(raw.decode("ascii"))
        if (not isinstance(files, dict) or "launch.py" not in files
                or json.dumps(files, indent=2, sort_keys=True).encode("ascii") != raw):
            raise ValueError
    except (OSError, ValueError):
        raise ValueError("Missing or unreadable checksums.json. Re-extract the original archive.") from None
    for name, digest in files.items():
        try:
            content = (ROOT/name).read_bytes()
            actual = hashlib.sha256(content).hexdigest()
        except OSError:
            raise ValueError("Re-extract the original archive. Missing or unreadable file - " + name) from None
        if actual != digest:
            raise ValueError("Re-extract the original archive. File changed - " + name)
        if name == "launch.py":
            check_version(content)
    build = hashlib.sha256(raw).hexdigest()[:12]
    if report:
        print("Build", build, flush=True)
        print("Mod version", MOD_VERSION, flush=True)
    return build


def check_game(build, compare=None, *, report=True):
    from compatibility import CheckError, group, level_files
    try:
        data = group(level_files(ROOT/"client"))
    except (CheckError, OSError, ValueError, KeyError, TypeError):
        raise ValueError("Cannot verify installed game data. Check the local game installation "
                         "and run Setup.cmd again.") from None
    if report:
        print("Game data", data)
        print("Share this compatibility code with your teammate", build+"-"+data, flush=True)
    if compare is None:
        return build+"-"+data
    other = compare.strip().lower()
    if (len(other) != 37 or other[12] != "-" or
            any(c not in "0123456789abcdef" for c in other[:12]+other[13:])):
        raise ValueError("Paste the full compatibility code from your teammate's Setup.cmd window.")
    if other[:12] != build:
        raise ValueError("The builds differ. Extract the same original ZIP on both PCs and run Setup.cmd.")
    if other[13:] != data:
        raise ValueError("The game data differs. Check both installations and use the same PC game edition.")
    print("The build and installed level data match.", flush=True)


def clean_environment():
    """Nothing inherited may steer the game or the server. Every way in calls this."""
    for key in list(os.environ):
        if key.startswith(("OSO_", "R2_REGRESS_", "QA_", "P1081_")) or key == "RAYMAN2_USER_DIR":
            os.environ.pop(key)


def launcher_v1(action, game="", *options):
    """Non-interactive RayTogether entry point. Slot inspection never runs setup."""
    clean_environment()
    from net import host_slots
    saves = ROOT / "coop-saves"
    if action == "slots":
        rows = [host_slots.describe(host_slots.slot_path(saves, i)) for i in (1, 2, 3)]
        print(json.dumps(rows), flush=True)
        return 0
    if not game or action not in ("play", "server") or len(options) != (6 if action == "server" else 0):
        raise ValueError("Expected play GAME or server GAME ADDRESS PORT CAPACITY SLOT STOP IDENTITY.")
    build = check_files()
    setup(game)
    code = check_game(build)
    if action == "play":
        # In this process, so that a launcher can guard against updating a running
        # kit. play.main() asks nothing; only Play.cmd offers a crash report.
        import play
        previous = sys.argv
        try:
            sys.argv = ["play.py", "--compatibility", code]
            result = play.main() or 0
        finally:
            sys.argv = previous
        # sys.exit() needs a signed number to pass on a Windows exception code.
        return result - 0x100000000 if 0x80000000 <= result <= 0xffffffff else result
    import asyncio
    from net import host
    address, port, capacity, slot, stop, expected = options
    ip = select_address(ROOT / "server-ip.txt", address)[0]
    if not 1 <= int(port) <= 65535 or capacity not in ("2", "3", "4"):
        raise ValueError("Invalid server port or capacity.")
    if slot == "0":
        mode = ["--level", "Water_10", "--persistent"]
    else:
        path = host_slots.select_slot(saves, int(slot))
        info = host_slots.describe(path)
        if info["State"] not in ("new", "continue") or info.get("Identity", "new") != expected:
            raise ValueError("The selected story changed. Please select your save again.")
        mode = ["--story", "--campaign", str(path)]
    args = host.parse_args(mode + ["--bind", ip, "--port", port, "--capacity", capacity,
                                   "--players", "2", "--stop-file", stop])
    args.compatibility = code
    args.session_status = True
    args.include_loopback = True
    if not Path(stop).exists():
        asyncio.run(host.run(args))
    return 0


def main():
    from sys import argv
    if argv[1:2] == ["--launcher-v1"]:
        if len(argv) < 3:
            raise ValueError("Expected slots, play, or server.")
        return launcher_v1(*argv[2:])
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("setup", "server", "play"))
    parser.add_argument("--game")
    address = parser.add_mutually_exclusive_group()
    address.add_argument("--ip", help="Server IPv4 for this run only")
    address.add_argument("--choose-ip", action="store_true", help="Choose a server address for this run only")
    parser.add_argument("--compare", help="Check a teammate's compatibility code after setup")
    parser.add_argument("--port", type=int)
    parser.add_argument("--recovery-check", nargs="?", const="", metavar="SAVE_FOLDER",
                        help="Server only. Inspect this Story or another local coop-saves folder without starting.")
    parser.add_argument("--capacity", type=int, choices=(2,3,4), help="Standalone seat limit, default 2")
    parser.add_argument("--story", action="store_true", help="Run the shared story instead of Water_10")
    parser.add_argument("--prepare-only", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--stop-file", type=Path, help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.compare is not None and (args.action != "setup" or args.game is not None):
        parser.error("Use Setup.cmd --compare CODE after setting up both PCs.")
    if args.action != "server" and (args.ip is not None or args.choose_ip or args.story):
        parser.error("Use Server.cmd to select the network address or story mode.")
    if args.recovery_check is not None and (args.action != "server" or args.ip is not None
            or args.choose_ip or args.game is not None or args.port is not None
            or args.prepare_only or args.stop_file is not None):
        parser.error("Use Server.cmd --recovery-check with only an optional coop-saves folder or --story.")
    if args.capacity is not None and (args.action != "server" or args.recovery_check is not None):
        parser.error("Use --capacity only when starting a standalone server.")
    if args.capacity is None:
        args.capacity = 2
    if args.port is None:
        args.port = 28772
    if args.action == "server" and not 1 <= args.port <= 65535:
        parser.error("Use a port between 1 and 65535")
    if sys.platform != "win32" or sys.version_info < (3, 8):
        raise ValueError("Use Windows with Python 3.8 or later.")
    os.chdir(ROOT)
    clean_environment()
    build = check_files()
    if args.recovery_check is not None:
        story_status(args.recovery_check or ROOT/"coop-saves", check=True, external=bool(args.recovery_check))
        return 0
    if args.action=="server" and args.story:
        if story_status(ROOT/"coop-saves", capacity=args.capacity):
            return 0
    config = ROOT/"client/local.json"
    if args.compare is not None:
        if not config.is_file():
            raise ValueError("Run Setup.cmd on this PC before comparing codes.")
        return check_game(build, args.compare)
    if args.game or args.action == "setup" or not config.is_file():
        try:
            value = args.game or input("Paste your installed Rayman 2 folder or its Rayman2.exe path here > ")
        except EOFError:
            raise ValueError("Run Setup.cmd and select your installed game before starting.") from None
        setup(value)
    else:
        try:
            game = json.loads(config.read_text(encoding="utf-8-sig"))["gog"]
            if not isinstance(game, str) or not game.strip():
                raise ValueError
        except (OSError, ValueError, KeyError, TypeError):
            raise ValueError("Saved game location is unreadable. Run Setup.cmd again.") from None
        setup(game)
    if args.action == "setup":
        dll = Path(os.environ["SystemRoot"])/"SysWOW64"/"vcruntime140.dll"
        if not dll.is_file() and dll.parent.is_dir():
            raise ValueError("Install the Microsoft Visual C++ Redistributable (x86) and run Setup again.")
        check_game(build)
        for command in (["play.py", "--prepare-only"],
                        ["runtime.py", "patched", "patched/build/Release/Rayman2.exe", "unused", "--prepare-only"]):
            subprocess.run([sys.executable, "-B", *command], check=True)
        print("Ready. Compare the build and game data codes with your teammate.")
    elif args.action == "server":
        args.compatibility = check_game(build)
        serve(args)
    else:
        code = check_game(build)
        play = [sys.executable, "-B", "play.py", "--compatibility", code]
        if args.prepare_only:
            return subprocess.call(play + ["--prepare-only"])
        # Return control to Play.cmd so its temporary console closes. The
        # windowless launcher owns both game and optional server lifetimes.
        subprocess.Popen(play, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW)
        return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError, KeyError) as error:
        sys.exit("Playtest stopped. " + str(error))

