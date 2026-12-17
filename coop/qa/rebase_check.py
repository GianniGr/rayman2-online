"""Report native integration overlap against the clean PC-port revision.

python -B -m qa.rebase_check [--diff UPSTREAM.patch] [--source FRESH_CHECKOUT]
Use a Git diff from the exact base with standard a/ and b/ prefixes. A source
probe copies only the integration inputs into a private temporary directory.
It never applies a diff or runs any program from the supplied source tree.
"""
import argparse
import difflib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASE = "0379c83877bb864177912c00306d3f8db1423332"
ROLES = {"host": "patched", "client": "client"}
SUFFIXES = {".c", ".cpp", ".h", ".txt", ".cmake", ".py", ".inc"}
HUNK = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+\d+(?:,\d+)? @@")
# The installer reads these even when their text is unchanged.
INPUTS = {"Rayman2.exe/src/GAM/ZdxStuff.c", "GliDX6vf.dll/include/GliDX6vf/GliDX6vf.h"}


def regions(before, after):
    """One-based inclusive base ranges. An insertion touches both neighbors."""
    matcher = difflib.SequenceMatcher(None, before.splitlines(), after.splitlines(), autojunk=False)
    return [(lo+1, hi) if lo < hi else (lo, lo+1)
            for tag, lo, hi, _, _ in matcher.get_opcodes() if tag != "equal"]


def diff_regions(text):
    """Index real removals and insertions, ignoring unchanged context lines."""
    edits = {}
    name = None
    cursor = None
    for line in text.splitlines():
        if line.startswith("diff --git "):
            if not line.startswith("diff --git a/") or " b/" not in line:
                raise ValueError("Expected standard unquoted Git paths with a/ and b/ prefixes")
            name, to = line[len("diff --git a/"):].split(" b/", 1)
            edits[name] = dict(destination=to, ranges=[])
            cursor = None
        elif name is not None:
            match = HUNK.match(line)
            if match:
                cursor = int(match[1]) + int(match[2] == "0")
            elif cursor is not None:
                if line.startswith("+"):
                    edits[name]["ranges"].append((cursor-1, cursor))
                elif line.startswith("-"):
                    edits[name]["ranges"].append((cursor, cursor))
                    cursor += 1
                elif line.startswith(" "):
                    cursor += 1
            elif line.startswith("deleted file mode "):
                edits[name]["destination"] = None
    if not edits:
        raise ValueError("No Git diff headers found")
    return edits


def compare(name, spans, edits):
    change = edits.get(name)
    if change is None:
        return "untouched"
    if change["destination"] is None:
        return "removed"
    if change["destination"] != name:
        return "moved to "+change["destination"]
    if not change["ranges"]:
        return "inspect metadata or binary change"
    if any(a <= d and c <= b for a,b in spans for c,d in change["ranges"]):
        return "overlap"
    return "same file"


def inventory(root):
    result = {}
    with tarfile.open(root/"base.tar") as archive:
        for member in archive:
            path = PurePosixPath(member.name)
            if not member.isfile() or path.suffix.lower() not in SUFFIXES:
                continue
            if path.is_absolute() or ".." in path.parts or ":" in member.name or "\\" in member.name:
                raise ValueError("Unexpected baseline member")
            before = archive.extractfile(member).read().replace(b"\r\n", b"\n")
            for role, tree in ROLES.items():
                target = root/tree/member.name
                if not target.is_file():
                    if member.name.startswith(("Rayman2.exe/src/", "Rayman2.exe/include/")):
                        raise ValueError(f"Incomplete {role} tree, missing {member.name}")
                    continue
                after = target.read_bytes().replace(b"\r\n", b"\n")
                if before != after:
                    result.setdefault(member.name, {})[role] = regions(before, after)
    return result


def probe(source, files, role):
    with tempfile.TemporaryDirectory(prefix="port-probe-") as work:
        root = Path(work)
        for name in sorted(set(files) | INPUTS):
            original = source/name
            if not original.is_file():
                return "missing "+name
            output = root/name
            output.parent.mkdir(exist_ok=True, parents=True)
            output.write_bytes(original.read_bytes())
        (root/"GliGL3vf.dll/include").mkdir(exist_ok=True, parents=True)
        cmds = [["-c", "import install,sys;from pathlib import Path;install.setup(Path(sys.argv[1]),sys.argv[2]=='host')",
                 str(root), role]]
        if role == "client":
            cmds.append(["wgl/install.py", str(root)])
        for cmd in cmds:
            run = subprocess.run([sys.executable, "-B", *cmd], cwd=ROOT, capture_output=True,
                                 timeout=90, text=True, errors="replace")
            if run.returncode:
                return "installer failed, "+(run.stderr.strip().splitlines() or ["unknown error"])[-1]
    return "installer passed"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path)
    parser.add_argument("--diff", type=Path)
    args = parser.parse_args()
    files = inventory(ROOT)
    edits = diff_regions(args.diff.read_text(encoding="utf-8", errors="replace")) if args.diff else {}
    report = dict(base=BASE, upstream_files=len(files),
                  changed_per_role={role:sum(role in f for f in files.values()) for role in ROLES},
                  areas={})
    for name, roles in sorted(files.items()):
        spans = set(span for by_role in roles.values() for span in by_role)
        info = dict(roles=list(roles), regions=len(spans))
        if args.diff:
            info["upstream"] = compare(name, spans, edits)
        report["areas"][name] = info
    if args.source:
        report["probes"] = {role:probe(args.source, files, role) for role in ROLES}
    report["scope"] = "Source changes only. Compile and test engine behavior, save formats and protocol separately."
    print(json.dumps(report, indent=2))
    if args.source and any(v != "installer passed" for v in report["probes"].values()):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
