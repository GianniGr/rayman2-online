"""Offline x86 camera check. Run with -B and --reference KIT [--opening new-game-2p-appn95p7]."""
import argparse
import importlib.util
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

KIT = Path(__file__).resolve().parents[1]


def scripts():
    from qa.grapple_script import read_level
    from qa.mask_profiles import levels, nodes
    from qa.ski_profiles import Script

    fixed = read_level(levels(), "Fix.sna")
    ray = Script(fixed, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    cam = Script(fixed, (0x12e60, 2, 1, 1, "StdCamer"), 11, 464, 97)
    nodes(fixed, ray.rule(39)+747*8, (2,11), (2,12), (23,0x1b4e4c), (11,0), (12,1),
          (2,11), (2,12), (23,0x1b4e4c), (11,10), (12,9))
    reflex = cam.ptr(cam.ptr(cam.ptr(cam.ptr(cam.model+4)))+8)
    nodes(fixed, reflex+159*8, (0,0), (1,4), (11,10), (12,9), (0,8), (4,500))
    nodes(fixed, reflex+180*8, (4,69), (28,cam.target(11)))
    nodes(fixed, cam.rule(11,3)+7*8, (4,491), (12,37), (13,0x42c80000),
          (4,491), (12,38), (13,0x40a00000), (4,447), (12,1), (12,1), (13,0x41100000),
          (4,448), (12,1), (12,1), (13,0x41100000))
    nodes(fixed, cam.macro(2)+30*8, (4,444), (4,493))
    key = "Jail_20/Jail_20.sna"
    jail = read_level(levels(), key, {key:"78fb4cade58406184f7f0dcc0ca3a705db0c87c65cc7fb0f10afed7d2154f6da"})
    cut = Script(jail, (0xb845, 30, 18, 22, "SUN_PosCam_Cut_Tuyo"), 4, 30, 7)
    nodes(jail, cut.rule(2)+30*8, (4,69), (28,cut.target(3)))
    nodes(jail, cut.rule(3)+90*8, (2,24), (23,0x1b4e54), (4,496), (12,1), (12,1), (3,0))
    nodes(jail, cut.rule(3)+20*8, (4,69), (28,cut.target(2)))
    print("PC scripts: Ray I39 -> camera d10=9 -> I11, target constants 37/38, distance 9; #30 cut")


def path_samples(folder):
    if not folder:
        return "".join(f"{n} 85 {700-.5*n} 140 {450-.25*n}\n" for n in range(1,601))
    trace = sorted(folder.glob("*.trace"))[1].read_text().splitlines()
    events = ["EDGE 5338 Jail_20 30 18 22 0 2 3", "EDGE 5340 Jail_20 30 18 22 0 3 2",
              "EDGE 5376 Jail_20 1 0 0 1 1 15", "EDGE 5694 Jail_20 2 1 1 0 1 11",
              "AUTO 6173 SCENE 18 112"]
    assert [r for r in trace if r in events] == events
    samples = []
    with next(folder.glob("*.world.log")).open() as source:
        for line in source:
            row = line.split()
            tick = int(row[1])
            if tick < 5531:
                continue
            if tick > 6282:
                break
            if row[0] == "SCENE":
                assert row[2] == "0"
            if row[0] == "KEYS":
                stamp, clip = tick, int(row[10]) >> 16
            if row[0] == "STATE":
                assert tick == stamp == 5531+len(samples)
                samples.append((tick,clip,*map(float,row[2:5])))
    assert len(samples)==752 and {s[1] for s in samples} == {0,85,152,154,157}
    peak = max(math.dist(a[2:],b[2:]) for a,b in zip(samples,samples[1:]))
    assert .7 < peak < .73
    print(f"Recorded P1 trajectory: {len(samples)} steps; peak {peak*60:.2f} units/s")
    return "".join(" ".join(map(str,s))+"\n" for s in samples)


def part(text, start, end):
    i = text.index(start)
    return text[i:text.index(end,i+len(start))]


def install(root,work,source):
    spec=importlib.util.spec_from_file_location("view_install",source/"view/install.py")
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    with tarfile.open(root/"base.tar") as archive:
        for name in ("AI/CAM_Proc.c","AI/CAM_Fnct.c","AI/Operator.c","GAM/GameEng.c",
                     "HIE/HieDraw.c","INO/INO.c","SCT/Sectdraw.c"):
            path="Rayman2.exe/src/"+name
            (work/path).parent.mkdir(parents=True,exist_ok=True)
            (work/path).write_bytes(archive.extractfile(path).read())
    module.__file__=str(root/"view/install.py")  # no overlay of oso_view.h/oso_remote.h needed
    module.install(work)
    return work/"Rayman2.exe/src/AI/CAM_Proc.c"


def generate(root,source,work):
    native=root/"client/Rayman2.exe/src"
    header=(source/"view/oso_camera_follow.h").read_text()
    engine=(native/"GAM/GameEng.c").read_bytes()
    camera=install(root,work,source)
    installed=camera.read_text()
    overlay=b'#include "'+(source/"view/oso_camera_follow.h").as_posix().encode()+b'"'
    (work/"GameEng.c").write_bytes(engine.replace(b'#include "../oso_camera_follow.h"',overlay))
    (work/"CAM_Proc.c").write_bytes(camera.read_bytes())
    speed=(native/"AI/CAM_Base.c").read_text().split("void CAM_fn_vComputeSpeed(",1)[1]
    parser=(native/"MEC/DNMCame.c").read_text()
    constants=(native/"GAM/Actions/cineinfo.c").read_text()
    helpers="#pragma warning(push)\n#pragma warning(disable:4101 4244)\n"
    helpers+=part(parser,"void __cdecl DNM_fn_vDynamicsCameraPositionParsing", "typedef int DNMCame_")
    helpers+=part(constants,"void CAM_fn_vLoadCameraConstants(void)", "MTH3D_tdstVector *fn_p_CineinfoGetSightAxis")
    helpers+=part(constants,"void CAM_fn_vAverageSpeed(", "void CAM_fn_vAveragePosition(")
    helpers+=part((native/"AI/CAM_Tool.c").read_text(),"ACP_tdxBool CAM_fn_bPersoIsMoving(","ACP_tdxBool CAM_fn_bPersoIsTurning(")
    helpers+=part((native/"AI/CAM_Vis.c").read_text(),"char CAM_fn_cCanResetConstraintMoveVisFailure(","void CAM_fn_vRestoreNormalState(")
    helpers+=part(speed,"void CAM_fn_vConstraintMoveAfterVisFailure(", "char cJustBetterPos")
    helpers+="#pragma warning(pop)\n"
    helpers+="static void compute(CAM_tdstUpdateCamera *_p_stStruct) {\n"
    helpers+="MTH3D_tdstVector stTempVector; float xNorm,xNorm2;\n"
    helpers+="if (!CAM_fn_cCanResetConstraintMoveVisFailure(_p_stStruct,&_p_stStruct->stWantedCameraPos)) CAM_fn_vConstraintMoveAfterVisFailure(_p_stStruct);\n"
    helpers+=part(speed,"xNorm = MTH_C_ZERO;", "if(!(_p_stStruct->hCineinfoWork->uwDNMFlags & DNM_CAM_C_NoAngularParsing))")+"}\n"
    helpers+=part(header,"typedef struct {","static OsoAxisOwner oso_rendered_owner")
    helpers+=part(header,"static OsoAxisOwner oso_axis_owner(void)","static void oso_camera_submit")
    if "oso_jail_slide_step(" in installed:
        helpers+="#define PATCHED 1\n"
        helpers+=part(header,"typedef struct {\n    OsoAxisOwner owner;","#endif")
        helpers+=part(header,"float oso_jail_slide_step(","/* Scope the missing #36")
    else:
        assert source==root
    helpers+="static void step(CAM_tdstUpdateCamera *camera) {\n"
    helpers+="CAM_tdstUpdateCamera stStruct=*camera; MS_tdxHandleToCineinfo hCineinfo=stStruct.hCineinfo;\n"
    helpers+=part(installed,"    extern float oso_ski_lens_work","    CAM_fn_vSendParametersToParsing(&stStruct);")
    helpers+="*camera=stStruct;\n"
    if "oso_jail_slide_step(" in installed:
        helpers+=part(header,"    oso_slide_previous=oso_slide_now;", "#endif")
    helpers+="}\n"
    (work/"slide.inc").write_text(helpers)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--reference",type=Path,required=True,help="Unmodified pair 20 or pair 27")
    p.add_argument("--opening",type=Path)
    args=p.parse_args()
    root=args.reference.resolve()
    sys.path.insert(0,str(root))
    scripts()
    samples=path_samples(args.opening)
    config=(root/"client/build/build.ninja").read_text().split("GameEng.c.obj:",1)[1].splitlines()
    flags=" ".join(line.split(" = ")[1] for line in config[1:5] if line.strip().startswith(("DEFINES","INCLUDES")))
    src=root/"client/Rayman2.exe/src"
    setup=Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat"
    for source in (root,KIT):
        with tempfile.TemporaryDirectory(dir=KIT) as temp:
            work=Path(temp)
            generate(root,source,work)
            shutil.copyfile(KIT/"view/test_jail_slide.c",work/"test_jail_slide.c")
            shutil.copyfile(root/"view/test_camera_follow.c",work/"test_camera_follow.c")
            (work/"check.cmd").write_text(
                f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
                f'cl /nologo /Zs {flags} /I"{src}/GAM" /I"{src}" GameEng.c CAM_Proc.c\n'
                f'if errorlevel 1 exit /b 1\n'
                f'cl /nologo /std:c11 /W3 /WX /D_CRT_SECURE_NO_WARNINGS /I"{source}/view" /I"{root}/view" test_camera_follow.c\n'
                f'if errorlevel 1 exit /b 1\ntest_camera_follow.exe\nif errorlevel 1 exit /b 1\n'
                f'cl /nologo /std:c11 /O2 /W3 /WX /D_WINDOWS {flags} /I"{root}/view" test_jail_slide.c\n'
                f'if errorlevel 1 exit /b 1\ntest_jail_slide.exe\n')
            env=dict(os.environ,TEMP=temp,TMP=temp)
            env.pop("OSO_CAMERA_LOG",None)
            subprocess.run(["cmd","/d","/c","check.cmd"],cwd=work,env=env,input=samples,text=True,check=True)


if __name__=="__main__":
    main()
