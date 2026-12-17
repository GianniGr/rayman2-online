"""python runtime.py CHECKOUT EXE OUT [regress run flags] [--prepare-only]"""
import configparser
import os
from pathlib import Path
import shutil
import sys
import tempfile


def silent_sandbox(box, game):
    """Verify the private master switch before a regression can start."""
    relative = Path("DLL") / "Snd_Cpa.ini"
    ini = Path(box) / relative
    if ini.resolve().parent != Path(box).resolve() / "DLL" or ini.samefile(Path(game) / relative):
        raise RuntimeError("The playtest must have a private sound configuration")
    settings = configparser.ConfigParser(interpolation=None)
    settings.read_string(ini.read_bytes().decode("latin-1"))
    if settings.get("Options", "Sound_ON_OFF", fallback="") != "OFF":
        raise RuntimeError("Playtest sound is not disabled; cancelling launch")


def quiet_test_errors():
    """Only for hidden test launchers. Children inherit these process flags."""
    if os.name == "nt":
        import ctypes
        kernel = ctypes.WinDLL("kernel32")
        # SEM_FAILCRITICALERRORS, SEM_NOGPFAULTERRORBOX, SEM_NOOPENFILEERRORBOX
        kernel.SetErrorMode(kernel.GetErrorMode() | 0x8003)


def enable_diagnostics(regress, box):
    import ctypes as c
    from ctypes import wintypes as w
    from threading import Timer

    name = "Rayman2Regress" + os.path.basename(box)
    user = c.WinDLL("user32", use_last_error=True)
    callback = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    user.OpenDesktopW.argtypes = [w.LPCWSTR, w.DWORD, w.BOOL, w.DWORD]
    user.OpenDesktopW.restype = w.HANDLE
    user.CloseDesktop.argtypes = [w.HANDLE]
    user.EnumDesktopWindows.argtypes = [w.HANDLE, callback, w.LPARAM]
    user.EnumChildWindows.argtypes = [w.HWND, callback, w.LPARAM]
    user.GetClassNameW.argtypes = user.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, c.c_int]

    @callback
    def describe(hwnd, child):
        kind, title = c.create_unicode_buffer(256), c.create_unicode_buffer(2048)
        user.GetClassNameW(hwnd, kind, len(kind))
        user.GetWindowTextW(hwnd, title, len(title))
        print("  " if child else "", kind.value, ascii(title.value), flush=True)
        if not child:
            user.EnumChildWindows(hwnd, describe, 1)
        return True

    def inspect(delay):
        desk = user.OpenDesktopW(name, 0, False, 0x41)
        if not desk:
            print("OpenDesktop failed", c.get_last_error(), flush=True)
            return
        try:
            print(name, delay, flush=True)
            if not user.EnumDesktopWindows(desk, describe, 0):
                print("EnumDesktopWindows failed", c.get_last_error(), flush=True)
        finally:
            user.CloseDesktop(desk)

    launch = regress.launch_on_desktop

    def monitored(*args):
        timers = [Timer(delay, inspect, (delay,)) for delay in (5, 10)]
        for timer in timers:
            timer.start()
        try:
            return launch(*args)
        finally:
            for timer in timers:
                timer.cancel()

    regress.launch_on_desktop = monitored


def main(checkout, exe, out, *flags):
    sys.dont_write_bytecode = True
    root = Path(checkout).resolve(strict=True)
    exe = Path(exe).resolve(strict=True)
    out = Path(out).resolve()
    with tempfile.TemporaryDirectory(prefix="r2run-", dir=str(Path(__file__).resolve().parent)) as box:
        # Set before importing run so BOX is private and regress skips taskkill.
        os.environ["R2_RUN_BOX"] = box
        sys.path.insert(0, str(root / "tools"))
        import regress
        run = regress.run
        if run.BOX != box or not run.WINDOWS:
            raise RuntimeError("Expected a private Windows sandbox")
        if not (root / "local.json").exists():
            raise RuntimeError("Run setup.ps1 with -Game before starting the host")
        game = Path(run.game_dir()).resolve(strict=True)
        def verify_output(path):
            if game in path.parents or game == path or path == exe:
                raise ValueError("Choose a separate output file outside the install")

        verify_output(out)
        original_run = regress.do_run
        original_sound_off = regress.sound_off

        def mute():
            original_sound_off()
            silent_sandbox(box, game)

        regress.sound_off = mute

        def checked_run(args):
            if args.record:
                verify_output(Path(args.record).resolve())
            # Hidden graphical replays used to request --sound explicitly.
            # Apply this after parsing so even old replay scripts stay silent.
            if not args.window or not args.record:
                args.sound = False
                os.environ.update(SDL_AUDIO_DRIVER="dummy", SDL_AUDIODRIVER="dummy")
            return original_run(args)

        regress.do_run = checked_run
        if os.environ.get("OSO_DIAG") == "1":
            enable_diagnostics(regress, box)
        if not hasattr(os.path, "isjunction"):
            # Only queried on the new box's DLL folder, always a physical copy.
            os.path.isjunction = lambda path: False
        run.link_file = lambda link, target: shutil.copyfile(target, link)
        run.junction = lambda link, target: shutil.copytree(target, link)
        print("R2_RUN_BOX", box, flush=True)
        if "--prepare-only" in flags:
            run.build_sandbox(str(exe))
            regress.sound_off()
            for name in ("DLL/Snd_Cpa.ini", "ubi.ini", "Data/World/Levels"):
                if (Path(box) / name).samefile(game / name):
                    raise RuntimeError("Shared install path: " + name)
            print("Prepared private copies without launching")
            return 0
        out.parent.mkdir(parents=True, exist_ok=True)
        if "--window" not in flags:
            quiet_test_errors()
        sys.argv = [regress.__file__, "run", str(exe), str(out), *flags]
        return regress.main()


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
