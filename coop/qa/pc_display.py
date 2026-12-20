"""Hidden Windows client: change sound, restart and toggle the display twice.

Run from the kit with `python -B -m qa.pc_display`. Only the regression
desktop created for this invocation receives messages. No global key events.
"""
import configparser
import ctypes
from ctypes import wintypes as w
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
SOUND = """120 125 ENTER
300 305 DOWN
370 375 ENTER
470 475 DOWN
510 515 ENTER
"""
CHANGE = """620 625 UP
690 703 LEFT
760 770 LEFT
"""
VIDEO = """120 125 ENTER
300 305 DOWN
370 375 ENTER
500 505 ENTER
640 645 DOWN
710 715 DOWN
780 785 DOWN
990 995 ENTER
1150 1155 DOWN
1230 1235 DOWN
1320 1325 LEFT
1450 1455 UP
1560 1565 UP
1710 1715 ENTER
1850 1855 UP
1940 1945 UP
2010 2015 ENTER
"""
# Video > Port Options > Graphics > Toggle Fullscreen. Both Back actions
# should return to Video on Port Options, one Up from Toggle Fullscreen.
GRAPHICS = """120 125 ENTER
300 305 DOWN
370 375 ENTER
500 505 ENTER
640 645 DOWN
710 715 DOWN
780 785 DOWN
850 855 DOWN
940 945 ENTER
1080 1085 DOWN
1150 1155 DOWN
1220 1225 DOWN
1290 1295 DOWN
1380 1385 ENTER
1520 1525 DOWN
1640 1645 ENTER
1780 1785 ESC
1920 1925 ESC
2060 2065 UP
2180 2185 ENTER
2360 2365 ENTER
"""


def alt_enter(box):
    user = ctypes.WinDLL("user32", use_last_error=True)
    user.OpenDesktopW.restype = w.HANDLE
    user.OpenDesktopW.argtypes = [w.LPCWSTR,w.DWORD,w.BOOL,w.DWORD]
    user.CloseDesktop.argtypes = [w.HANDLE]
    callback = ctypes.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
    user.EnumDesktopWindows.argtypes = [w.HANDLE,callback,w.LPARAM]
    user.GetClientRect.argtypes = [w.HWND,ctypes.POINTER(w.RECT)]
    user.GetClassNameW.argtypes = [w.HWND,w.LPWSTR,ctypes.c_int]
    user.PostMessageW.argtypes = [w.HWND,w.UINT,w.WPARAM,w.LPARAM]
    desktop = user.OpenDesktopW("Rayman2Regress"+box.name,0,False,0x41)
    if not desktop:
        raise ctypes.WinError(ctypes.get_last_error())
    windows = []

    @callback
    def collect(hwnd, _):
        rect = w.RECT()
        name = ctypes.create_unicode_buffer(256)
        user.GetClassNameW(hwnd,name,256)
        if user.GetClientRect(hwnd,ctypes.byref(rect)) and rect.right >= 480 and rect.bottom >= 320:
            print("Hidden desktop window",name.value,rect.right,rect.bottom)
            if "rayman" not in name.value.lower():
                return True
            windows.append(hwnd)
        return True

    try:
        user.EnumDesktopWindows(desktop,collect,0)
        if len(windows)!=1 or not user.PostMessageW(windows[0],0x104,13,0x201c0001):
            raise RuntimeError(f"Could not toggle the isolated game window: {len(windows)} matches")
    finally:
        user.CloseDesktop(desktop)


def run(folder, script, captures, toggle=False):
    folder.mkdir()
    settings = folder.parent/"profile.ini"
    keys,log = folder/"keys",folder/"gl.log"
    keys.write_text(script, encoding="ascii")
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env.update(OSO_SETTINGS=str(settings), OSO_PROFILE=str(folder/"profile.txt"),
               OSO_GL_LOG=str(log), OSO_FRAME_BMP=str(folder/"shot"),
               OSO_CAPTURE_AT=",".join(map(str,captures)), R2_REGRESS_ADVSET="1")
    cmd = [sys.executable,"-B","runtime.py","client","client/build/Release/Rayman2.exe",
           str(folder/"frames"),"--gl3","--level","-","--input",str(keys),"--frames",
           str(captures[-1]+60),"--timeout","100","--present","1","--ini","LanguageChosen=0"]
    with subprocess.Popen(cmd,cwd=ROOT,env=env,stdout=subprocess.PIPE,text=True) as child:
        marker = child.stdout.readline().strip()
        if not marker.startswith("R2_RUN_BOX "):
            raise RuntimeError(marker)
        box = Path(marker.split(" ",1)[1])
        if toggle:
            until = time.monotonic()+80
            while not (folder/f"shot-{captures[0]:04}.bmp").exists():
                if child.poll() is not None or time.monotonic()>until:
                    raise RuntimeError("Missing pre-toggle frame")
                time.sleep(.02)
            try:
                alt_enter(box)
            except Exception:
                child.communicate(timeout=115)
                raise
        if child.wait(timeout=115):
            raise RuntimeError(child.stdout.read())
    frames = [tuple(map(int,m)) for m in re.findall(r"dimensions=(\d+)x(\d+)",log.read_text())]
    config = configparser.ConfigParser()
    config.read(settings)
    audio = config.getint("Client","Music"),config.getint("Client","Effects")
    windowed = config.getboolean("Client","Windowed",fallback=False)
    print(folder.name,frames,audio,"windowed",windowed,flush=True)
    assert len(frames)==len(captures)
    return frames,audio,windowed


def main():
    folder = Path(tempfile.mkdtemp(prefix="pc-display-",dir=ROOT/"buildlogs"))
    print(folder,flush=True)
    (native,framed,back,full,again),_,mode = run(folder/"graphics",GRAPHICS,[1590,1730,2020,2300,2480])
    assert mode and framed[0]<native[0] and abs(framed[0]*native[1]/native[0]-framed[1])<=1
    assert back==framed and full==native and again==framed
    (first,last),audio,mode = run(folder/"toggle",SOUND+CHANGE,[300,850],True)
    assert first==framed and last==native and not mode and 0<=audio[0]<127
    (again,),restored,mode = run(folder/"restart",SOUND,[850])
    assert again==native and not mode and restored==audio
    sizes,restored,mode = run(folder/"video",VIDEO,[950,1100,1390,1510,1810,2110])
    assert sizes==[native,framed,framed,framed,native,native] and not mode and restored==audio
    settings=configparser.ConfigParser()
    settings.read(folder/"profile.ini")
    assert settings.getint("Client","Resolution")==1  # Medium after returning from Luminosity
    print("PASS Options > Video, Port Options > Graphics, Alt+Enter, music input and restoration")


if __name__ == "__main__":
    main()
