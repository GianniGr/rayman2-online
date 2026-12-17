"""Local viewing demo. Leave open until the user explicitly stops it."""
import atexit,os,sys,subprocess,threading,socket,time,shutil,tempfile
from pathlib import Path
root=Path(__file__).resolve().parent
os.chdir(root)
demo=Path(tempfile.mkdtemp(prefix="oso-demo-"))
print("DEMO",demo,flush=True)
os.environ["R2_RUN_BOX"]=str(demo)
sys.path.insert(0,str(root/"client/tools"))
import regress
run=regress.run
if not hasattr(os.path,"isjunction"): os.path.isjunction=lambda p:False
run.link_file=lambda a,b:shutil.copyfile(b,a)
run.junction=lambda a,b:shutil.copytree(b,a)
exe=run.build_sandbox(str(root/"client/build/Release/Rayman2.exe"))
regress.sound_off()
if not any(flag in sys.argv for flag in ("--glide","--wrapper","--native")):
    for k,v in regress.GL3_KEYS:run.set_ini(str(demo/"ubi.ini"),k,v)
elif "--glide" in sys.argv:
    for name in ("glide2x.dll","3DfxSpl2.dll"):
        shutil.copyfile(Path(run.game_dir())/name,demo/name)
else:
    for k,v in regress.DX6_KEYS:run.set_ini(str(demo/"ubi.ini"),k,v)
if "--wrapper" in sys.argv:
    for name in ("ddraw.dll","dxcfg.ini"):
        shutil.copyfile(Path(run.game_dir())/name,demo/name)
    ini=demo/"dxcfg.ini"
    ini.write_text(ini.read_text().replace("clipcursor=true","clipcursor=false"))
health_test="--health-check" in sys.argv
if health_test:
    os.environ["OSO_TEST_DEATH"]="1"
    os.environ["OSO_CAPTURE_AT"]="180,420,650,850,1020,1170,1300,1450,1560,1650,1750,1850"
    sys.argv.append("--check")
host=subprocess.Popen([sys.executable,"-B","net/host.py","--stop-file",str(demo/"stop-host"),"--port","0","--frames","1980" if health_test else "920" if "--check" in sys.argv else "216000"],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,creationflags=subprocess.CREATE_NO_WINDOW)
@atexit.register
def stop_host():
    if host.poll() is None:
        (demo/"stop-host").touch()
        host.wait(timeout=25)
while True:
    line=host.stdout.readline()
    print(line.strip(),flush=True)
    if line.startswith("READY "):
        port=int(line.split()[1])
        break
    if not line:raise SystemExit("Failed to start host")
def idle():
    with socket.create_connection(("127.0.0.1",port)) as s:
        print(s.recv(128),flush=True)
        s.sendall(b"NAME Friend\n")
        s.settimeout(.04)
        seq=0
        nxt=time.monotonic()
        while True:
            if time.monotonic()>=nxt:
                seq+=1
                s.sendall(("INPUT %d 0\n"%seq).encode())
                nxt=time.monotonic()+.05
            try:
                if not s.recv(65536):return
            except socket.timeout:pass
threading.Thread(target=idle,daemon=True).start()
time.sleep(.12)
(demo/"empty.txt").touch()
env=dict(os.environ,OSO_DEMO_WINDOW="1",OSO_FRAME_BMP=str(demo/"frame.bmp"),OSO_GL_LOG=str(demo/"gl.txt"),OSO_TEST_PORT=str(port),OSO_PACE="1",R2_REGRESS_OUT=str(demo/"frames.txt"),R2_REGRESS_PRESENT="1",R2_REGRESS_FRAMES="2147483647",R2_REGRESS_INPUT=str(demo/"empty.txt"),R2_REGRESS_LEVEL="Morb_00",OSO_VIEW_LOG=str(demo/"view.txt"),OSO_LABEL_TRACE=str(demo/"labels.txt"),OSO_NET_LOG=str(demo/"net.txt"))
if "--check" in sys.argv:
    env["R2_REGRESS_FRAMES"]="1900" if health_test else "900"
    if health_test:
        (demo/"empty.txt").write_text("990 1012 UP\n1100 1122 UP\n1210 1232 UP\n1320 1342 UP\n")
        env["OSO_APPLY_LOG"]=str(demo/"apply.txt")
    from runtime import quiet_test_errors, silent_sandbox
    silent_sandbox(demo,run.game_dir())
    env.update(SDL_AUDIO_DRIVER="dummy",SDL_AUDIODRIVER="dummy")
    quiet_test_errors()
    code=regress.launch_on_desktop(exe,str(demo),env,60)
    print("Check exit",code,flush=True)
    raise SystemExit(0 if code==0 else 1)
env["OSO_SHOW_DEMO"]="1"
info = subprocess.STARTUPINFO()
info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
info.wShowWindow = 1
proc=subprocess.Popen([exe],cwd=demo,env=env,startupinfo=info)
print("game",proc.pid,"host",host.pid,flush=True)
(demo/"pids.txt").write_text(f"{proc.pid} {host.pid} {os.getpid()}")
code=proc.wait()
print("Game exited",hex(code & 0xffffffff),flush=True)

