from pathlib import Path
import tempfile, tarfile, sys, shutil
import install

names = ['CMakeLists.txt','Rayman2.exe/include/GAM/GAM_advset.h','GliDX6vf.dll/include/GliDX6vf/GliDX6vf.h']
names += ['Rayman2.exe/src/'+n for n in ('GLI/GLI_linkdrv.c','GAM/GAM_advset.c','HIE/HieDraw.c','GAM/Always.c','AI/Function.c','AI/Functio1.c','AI/Cond.c','AI/Intell.c','AI/Operator.c','AI/Keyword.c','AI/Procedur.c','GAM/Objinit.c','GAM/pc_winmain.c','GAM/GamSave.c','GAM/Engine.c','GAM/GameEng.c','GAM/ia_dnm.c','app/regress.c')]
names.append("Rayman2.exe/src/GAM/Basic.c")
names.append("Rayman2.exe/src/GAM/GamOpt.c")
names.append("Rayman2.exe/src/AI/ActMain.c")
names += ["Rayman2.exe/src/GAM/PlayAnim/playevts.c", "Rayman2.exe/src/SND/sndplay.c"]
names.append("Rayman2.exe/src/AI/DsgMem.c")
names.append("Rayman2.exe/src/AI/CAM_Fnct.c")
names.append("Rayman2.exe/src/AI/CAM_Proc.c")
names += ["Rayman2.exe/src/AI/CAM_Base.c", "Rayman2.exe/src/AI/CAM_Tool.c"]
names.append("Rayman2.exe/src/INO/INO.c")
names.append("Rayman2.exe/src/AI/FuncRay2.c")
names.append("Rayman2.exe/src/GAM/Collisio.c")
names.append("Rayman2.exe/src/GAM/Actions/SectInfo.c")
names.append("Rayman2.exe/src/SCT/Sectdraw.c")
names += ["Rayman2.exe/src/MEC/MECBase.c", "Rayman2.exe/src/MEC/MECBhv.c"]
# Restore the pristine collision routine after an optional grapple trace.
names.append("Rayman2.exe/src/GAM/ZdxStuff.c")
check_only = sys.argv[1:2] == ['--check-only']
targets = sys.argv[2:] if check_only else sys.argv[1:]
if not targets or any(arg not in ('patched','client','testclient') for arg in targets):
    raise SystemExit("Expected [--check-only] patched and/or client")
for arg in targets:
    dest = Path(arg)
    with tempfile.TemporaryDirectory() as d:
        base=Path(d)
        with tarfile.open('base.tar') as tf:
            for n in names:
                member = tf.extractfile(n)
                (base/n).parent.mkdir(exist_ok=True,parents=True)
                (base/n).write_bytes(member.read())
        install.setup(base,arg!='client')
        if check_only:
            print("Installer succeeded on temporary source for",arg)
            continue
        for path in base.rglob('*'):
            if not path.is_file(): continue
            dst=dest/path.relative_to(base)
            if not dst.exists() or dst.read_bytes()!=path.read_bytes():
                print(dst)
                shutil.copyfile(path,dst)
