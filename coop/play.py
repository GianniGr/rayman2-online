"""Launch the rendering build from a private copy of the user's Windows game data."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent


def client_environment(profile, gl, world_config, trace_dir=None):
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    if gl:
        # A launcher update replaces the whole kit. Keep only preferences
        # here; never import the native options file's solo save directory.
        folder = Path(os.environ["LOCALAPPDATA"]) / "RayTogether" / "Rayman2"
        folder.mkdir(parents=True, exist_ok=True)
        env["OSO_SETTINGS"] = str(folder / (profile + ".ini"))
    env["OSO_PROFILE"] = str(ROOT / ("profile-" + profile + ".txt"))
    env["OSO_AIR_HUD"] = "1"
    env.update(world_config)
    if trace_dir is not None:
        # A separate directory per launch keeps simultaneous clients and
        # repeated sessions distinct. Leave regression and scripted input off.
        trace_dir = trace_dir.resolve()
        trace_dir.mkdir(parents=True, exist_ok=True)
        logs = Path(tempfile.mkdtemp(prefix="guest-", dir=trace_dir))
        env["OSO_CAMERA_LOG"] = str(logs / "camera.log")
        env["OSO_APPLY_LOG"] = str(logs / "apply.log")
        print("Client playtest logs", logs, flush=True)
    return env


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepare-only", action="store_true", help="Check staging without opening any window")
    parser.add_argument("--compatibility", help=argparse.SUPPRESS)
    parser.add_argument("--profile", default="player", help="Separate local name and nameplate preferences")
    parser.add_argument("--world-profile", type=Path, help="Same reviewed world profile as the host")
    parser.add_argument("--trace-dir", type=Path, help="Record camera, health and placement data in a new guest directory")
    parser.add_argument("--gog-wrapper", action="store_true", help="Copy the installed GOG DirectDraw wrapper to this test copy")
    args = parser.parse_args()
    world_config = {}
    if args.world_profile is not None:
        from world.profiles import profile_env
        try:
            world_config = profile_env(args.world_profile)
        except (ValueError, OSError) as exc:
            parser.error(str(exc))
    if not args.profile.isascii() or not args.profile.isalnum() or len(args.profile) > 24:
        parser.error("Use a short alphanumeric profile identifier")
    client = ROOT / "client"
    exe = (client/"build/Release/Rayman2.exe").resolve(strict=True)
    if (client/"Rayman2.exe/src/GLI/null_driver.h").exists():
        raise SystemExit("Client tree contains the diagnostic renderer. Rebuild without --headless.")
    with tempfile.TemporaryDirectory(prefix="oso-play-") as folder:
        os.environ["R2_RUN_BOX"] = folder
        sys.path.insert(0,str(client/"tools"))
        import regress
        run = regress.run
        if not run.WINDOWS or run.BOX != folder:
            raise RuntimeError("Expected Windows and a new private data directory")
        if not hasattr(os.path,"isjunction"):
            os.path.isjunction = lambda path: False
        run.link_file = lambda link,target: shutil.copyfile(target,link)
        run.junction = lambda link,target: shutil.copytree(target,link)
        local = run.build_sandbox(str(exe))
        box = Path(folder)
        mappings = ROOT / "controllers.txt"
        if mappings.is_file():
            shutil.copyfile(mappings, box / "controllers.txt")
        gl = not args.gog_wrapper and (box / "DLL/GliGL3vf.dll").is_file()
        for key,value in (regress.GL3_KEYS if gl else regress.DX6_KEYS):
            run.set_ini(str(box/"ubi.ini"),key,value)
        if args.gog_wrapper:
            for name in ("ddraw.dll","dxcfg.ini"):
                shutil.copyfile(Path(run.game_dir())/name,box/name)
        assert not (box/"ubi.ini").samefile(Path(run.game_dir())/"ubi.ini")
        if args.prepare_only:
            print("Prepared private", "OpenGL" if gl else "DirectX", "client without opening a window.")
            return 0
        env = client_environment(args.profile, gl, world_config, args.trace_dir)
        if args.compatibility:
            env["OSO_COMPAT"] = args.compatibility
            from net.menu_host import run_client
            return run_client(ROOT,box,local,env,args.compatibility)
        return subprocess.call([local],cwd=folder,env=env)


if __name__=="__main__":
    try:
        sys.exit(main())
    except Exception as error:
        if os.name!="nt" or "--compatibility" not in sys.argv or "--prepare-only" in sys.argv:
            raise
        import ctypes
        ctypes.windll.user32.MessageBoxW(None,"Could not run the game.\n"+str(error),
                                       "OpenSpace Multiplayer",0x10)
        sys.exit(1)
