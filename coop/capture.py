"""Record the native frontend and in-level roster on loopback with one idle peer."""
import os,sys,threading,socket,subprocess,tempfile,time
from pathlib import Path
root=Path(__file__).resolve().parent
os.chdir(root)
out=Path(tempfile.mkdtemp(prefix="oso-menu-"))
print(out,flush=True)
script=(root/"menu/join.txt").read_text().split("# Type")[0]+"""680 685 DOWN
800 805 DOWN
945 950 ENTER
1820 1825 ESC
1950 1955 DOWN
2010 2015 DOWN
2130 2135 ENTER
2290 2295 DOWN
2370 2375 DOWN
2460 2465 DOWN
2530 2535 DOWN
"""
(out/"keys.txt").write_text(script)
(out/"profile.txt").write_text("Gianni\n1\n")
env=dict(os.environ,OSO_DEMO_WINDOW="1",R2_REGRESS_ADVSET="1",OSO_PROFILE=str(out/"profile.txt"),OSO_MENU_TRACE=str(out/"menu.txt"),OSO_FRAME_BMP=str(out/"snap"),OSO_CAPTURE_AT="290,395,441,549,650,724,865,910,1150,1430,1490,1560,1630,1700,1780,1940,2100,2250,2310,2420,2610",OSO_GL_LOG=str(out/"gl.txt"),OSO_VIEW_LOG=str(out/"view.txt"),OSO_PACE="1",OSO_NET_LOG=str(out/"net.txt"))
host=subprocess.Popen([sys.executable,"-B","net/host.py","--port","28772","--frames","1850"],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,creationflags=subprocess.CREATE_NO_WINDOW)
for line in host.stdout:
    print(line.strip(),flush=True)
    if line.startswith("READY "):break
else:raise SystemExit("Port unavailable")
def idle():
    with socket.create_connection(("127.0.0.1",28772)) as s:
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
subprocess.run([sys.executable,"-B","runtime.py","client","client/build/Release/Rayman2.exe",str(out/"frames.txt"),"--gl3","--level","-","--input",str(out/"keys.txt"),"--frames","2700","--timeout","105","--present","1","--ini","LanguageChosen=0"],env=env,check=True)
print((out/"menu.txt").read_text()[-1400:],flush=True)