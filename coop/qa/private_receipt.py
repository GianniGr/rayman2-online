"""Recheck one private ZIP against its own compile, Quick Play and Story evidence.

python -B -m qa.private_receipt ARCHIVE BUILDLOGS RUN --mirror
RUN is the recording prefix, for example v17. No staging, game launch or writes.
"""
import argparse
from contextlib import redirect_stdout
import hashlib
import io
import json
from pathlib import Path
import re
import zipfile

from qa.private_build import DLL, EXE, NAME
from qa.private_live import verify_vote_hud
from qa.progression_report import story_summary


def check(ok, error):
    if not ok:
        raise ValueError(error)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inspect_archive(archive, report):
    check(report["passed"] and report["build"] and not report["failed"] and
          report["stages"] and all(step["passed"] for step in report["stages"]),
          "Incomplete or failing local checks")
    prefix = NAME + "/"
    with zipfile.ZipFile(archive) as kit:
        if prefix+"checksums.json" not in kit.namelist():
            prefix = "OpenSpace-QuickPlay-Split-2P/"
        manifest = kit.read(prefix+"checksums.json")
        sums = json.loads(manifest)
        names = {prefix+n for n in sums} | {prefix+"checksums.json"}
        check(len(names)==len(sums)+1 and len(names)==len(kit.namelist()) and
              names==set(kit.namelist()), "Unexpected, missing or duplicate ZIP entry")
        check({"Setup.cmd","Server.cmd","Play.cmd","START-HERE.txt","launch.py"} <= sums.keys(),
              "Incomplete split launcher")
        for path, expected in sums.items():
            check(not path.startswith("/") and "\\" not in path and ":" not in path and
                  not {"..",".",""}.intersection(path.split("/")), "Unexpected relative path")
            check(digest(kit.read(prefix+path))==expected, "Digest mismatch for "+path)
        for role in ("client","patched"):
            check(sums[role+"/"+EXE]==report["executable_sha256"][role],
                  "Wrong native binary for "+role)
        check(sums[DLL]==report["renderer_sha256"],"Wrong rendering DLL")
    return digest(manifest)[:12]


def verify(archive, logs, run, mirror=False):
    check(re.fullmatch(r"[a-z0-9-]+",run), "Use a simple recording prefix")
    build = inspect_archive(archive,json.loads((logs/"coop-result.json").read_bytes()))
    def trace(label):
        data = (logs/(run+"-"+label+".txt")).read_text(encoding="utf-8-sig")
        check(set(re.findall(r"^Build (\S+)$",data,re.M))=={build}, "Stale "+label+" build")
        return data
    split = trace("split")
    story = trace("story")
    poses = re.findall(r"^Guest ([12]) seat ([12]) shared poses (\d+)$",split,re.M)
    check(len(poses)==2 and all({r[i] for r in poses}=={"1","2"} for i in (0,1))
          and min(int(r[2]) for r in poses)>=100 and
          "Sent WM_ACTIVATEAPP loss and restore" in split and
          "PASS Windows IP and port edits, dedicated server and two graphical guests" in split,
          "Incomplete two-client Quick Play")
    name = Path(story.splitlines()[0][len("Evidence "):]).name
    check(re.fullmatch(r"private-[\w-]+",name), "Missing Story recording")
    folder = logs/"evidence"/name
    with redirect_stdout(io.StringIO()):
        result = story_summary(folder)
    check(result["build"]==build, "Stale Story folder")
    result["votes"] = verify_vote_hud(folder/"fresh")
    if mirror:
        check("PASS read-only Story checks, exact mirror recovery and graphical restart" in story and
              '"campaign": "committed mirror"' in (folder/"resume/host.txt").read_text(),
              "Unverified Story mirror")
        for mode,missing in (("check",False),("mirror",True)):
            preview = (folder/(mode+".txt")).read_text()
            check("Build "+build in preview and "Read-only Story check" in preview and
                  ("main Story file is missing" in preview)==missing and
                  "Saved Story. Jail_20, visit 2." in preview, "Wrong recovery status")
    return dict(archive=archive.name,sha256=digest(archive.read_bytes()),build=build,
                poses={s:int(n) for _,s,n in poses},story=result,mirror_verified=mirror)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive",type=Path)
    cli.add_argument("logs",type=Path)
    cli.add_argument("run")
    cli.add_argument("--mirror",action="store_true")
    print(json.dumps(verify(**vars(cli.parse_args())),indent=2))
