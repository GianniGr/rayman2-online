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
names += ['Rayman2.exe/src/GAM/PlayAnim/PlayAnim.c', 'Rayman2.exe/src/MEC/MECCol.c', 'Rayman2.exe/src/GAM/Actions/Dynam.c', 'Rayman2.exe/src/MEC/MECTools.c', 'Rayman2.exe/src/MMG/SNA_reloc.c', 'Rayman2.exe/src/GAM/ZeMem.c']
names += ["Rayman2.exe/src/" + name for name in (
    "AGO/AGO.c", "AI/AI_Proto.c", "AI/Fields.c", "GAM/Actions/CollSet.c",
    "GLI/Object.c", "MEC/DNMCame.c")]
wgl_names = [
    "Rayman2.exe/src/GLI/DevVpt.c", "Rayman2.exe/src/GLI/Init_Gli_helpers.c",
    "GliGL3vf.dll/CMakeLists.txt", "GliGL3vf.dll/src/driver/ogl_drv.c",
    "GliGL3vf.dll/src/device/ogl_dev.c", "GliGL3vf.dll/src/render/ogl_draw.c",
    "GliGL3vf.dll/src/render/ogl_hw.c"]
check_only = sys.argv[1:2] == ['--check-only']
targets = sys.argv[2:] if check_only else sys.argv[1:]
if not targets or any(arg not in ('patched','client','testclient') for arg in targets):
    raise SystemExit("Expected [--check-only] patched and/or client")
for arg in targets:
    dest = Path(arg)
    with tempfile.TemporaryDirectory() as d:
        base=Path(d)
        with tarfile.open('base.tar') as tf:
            for n in names + (wgl_names if arg == 'client' else []):
                member = tf.extractfile(n)
                (base/n).parent.mkdir(exist_ok=True,parents=True)
                (base/n).write_bytes(member.read())
        install.setup(base,arg!='client')
        if arg == 'client':
            from wgl import install as renderer, pad_sdk
            if check_only and not (Path(tempfile.gettempdir()) / "opencode" / pad_sdk.NAME).is_file():
                raise SystemExit("Check requires the SDL3 SDK cached by setup")
            (base / "GliGL3vf.dll/include").mkdir(exist_ok=True)
            renderer.install(base)
        if check_only:
            print("Installer succeeded on temporary source for",arg)
            continue
        for path in base.rglob('*'):
            if not path.is_file(): continue
            dst=dest/path.relative_to(base)
            if not dst.exists() or dst.read_bytes()!=path.read_bytes():
                print(dst)
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(path,dst)
