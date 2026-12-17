"""Verify pause-menu hosting, adapter choice and cancelled startup in a private kit."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import zipfile

from qa.private_build import ROOT, NAME


def main():
    logs=Path(tempfile.mkdtemp(prefix="pause-host-",dir=ROOT/"buildlogs"))
    print(logs,flush=True)
    with tempfile.TemporaryDirectory(prefix="pause test ") as temp:
        work=Path(temp).resolve()
        with zipfile.ZipFile(ROOT/"buildlogs"/(NAME+".zip")) as archive:
            archive.extractall(work)
        kit=work/NAME
        sys.path.insert(0,str(kit))
        from net.menu_host import MenuHost
        from net.campaign import Campaign
        game=json.loads((ROOT/"client/local.json").read_text())["gog"]
        env={k:v for k,v in os.environ.items() if not k.startswith(("OSO_","R2_REGRESS_","R2_RUN_BOX"))}
        py=[sys.executable,"-B"]
        result=subprocess.check_output(py+["launch.py","setup","--game",game],
                                       cwd=kit,env=env,text=True,timeout=60)
        code,=[line.split()[-1] for line in result.splitlines()
               if line.startswith("Share this compatibility code")]
        # A pre-existing third slot ensures hosting cannot default to slot 1.
        saves=kit/"coop-saves"
        Campaign(saves/"story3.json",("Water_10",),"Water_10",dedicated=True)
        control=MenuHost(kit,work/"control",code,["127.0.0.1"],port=0)
        keys=logs/"keys"
        keys.write_text("120 125 ESC\n300 305 DOWN\n340 345 DOWN\n460 465 ENTER\n"
                        "535 540 ENTER\n595 600 DOWN\n640 645 DOWN\n710 715 ENTER\n"
                        "780 785 ESC\n950 955 ENTER\n1040 1045 DOWN\n1100 1105 DOWN\n"
                        "1180 1185 ENTER\n")
        env.update(R2_REGRESS_ADVSET="1",OSO_MENU_HOST=str(control.folder),
                   OSO_PACE="1",OSO_COMPAT=code,OSO_PROFILE=str(logs/"profile"),
                   OSO_MENU_TRACE=str(logs/"menu"))
        with (logs/"client.log").open("x") as out:
            client=subprocess.Popen(py+["runtime.py","patched","patched/build/Release/Rayman2.exe",
                str(logs/"frames"),"--dx6","--level","Morb_00","--input",str(keys),"--frames",
                "6250","--timeout","145","--ini","LanguageChosen=0"],cwd=kit,env=env,
                stdin=subprocess.DEVNULL,stdout=out,stderr=subprocess.STDOUT,
                creationflags=subprocess.CREATE_NO_WINDOW)
            servers=[]
            try:
                while client.poll() is None:
                    control.tick()
                    if control.process and control.process not in servers:
                        servers.append(control.process)
                    time.sleep(.035)
            finally:
                control.close()
                for path in control.folder.iterdir():
                    (logs/path.name).write_bytes(path.read_bytes())
                client.wait(timeout=160)
        trace=(logs/"menu").read_text()
        rest=trace
        for action in ("OSO:HostGame","3 CONTINUE WATER 10","OSO:Slot3","OSO:Back",
                       "OSO:HostGame","OSO:Slot3","host-join","start-session","Water_10"):
            _,found,rest=rest.partition(" "+action+" ")
            if not found:
                raise RuntimeError("Missing "+action)
        levels=(logs/"frames").read_text()
        if (" mode=9 lvl=Morb_00 " not in levels or levels.count(" mode=9 lvl=Water_10 ")<100
                or client.returncode or len(servers)!=2 or any(p.returncode for p in servers)
                or (saves/"story.json").exists() or (saves/"story2.json").exists()):
            raise RuntimeError("Unexpected level, save or process status")
        print("PASS pause menu cancel, rehost, third slot, solo load and both server exits")


if __name__=="__main__":
    main()
