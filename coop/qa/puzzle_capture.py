"""Bind raw puzzle logs to the executable observed around a single QA session."""
from contextlib import contextmanager
from hashlib import sha256
import json
from pathlib import Path


EXE = Path(__file__).resolve().parents[1]/"patched/build/Release/Rayman2.exe"
RECEIPT = "puzzle-capture.json"


def digest(path):
    value = sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(chunk)
    return value.hexdigest()


def raw_files(logs):
    # Derived reports, including passage.json, never participate in a proof.
    # Include only native traces and captured session inputs and outputs.
    return {path.relative_to(logs).as_posix(): digest(path)
            for path in sorted(logs.rglob("*")) if path.is_file()
            and (path.name == "route.json" or path.suffix in {
                ".trace", ".ai", ".log", ".edges", ".door", ".commit",
                ".frames", ".txt", ".bin", ".carry", ".puzzle"})}


@contextmanager
def capture(logs, scenario, exe=EXE):
    """Keep provenance even when the subsequent gameplay assertion fails."""
    before = digest(exe)
    try:
        yield
    finally:
        receipt = dict(scenario=scenario, before=before, after=digest(exe), files=raw_files(logs))
        with (logs/RECEIPT).open("x", encoding="utf-8") as out:
            json.dump(receipt, out, sort_keys=True, indent=2)


def evidence(logs, scenario):
    files = raw_files(logs)
    if not files:
        raise ValueError(f"No raw puzzle logs in {logs.name}")
    path = logs/RECEIPT
    build = None
    if path.exists():
        receipt = json.loads(path.read_text(encoding="utf-8"))
        build = receipt["before"]
        if (receipt["scenario"] != scenario or receipt["after"] != build
                or not isinstance(build, str) or len(build) != 64
                or any(c not in "0123456789abcdef" for c in build)):
            raise ValueError("Wrong capture type or executable changed during capture")
        if receipt["files"] != files:
            raise ValueError("Raw files changed after the capture")
    signature = sha256(json.dumps(files, sort_keys=True).encode("ascii")).hexdigest()
    return dict(folder=logs.name, raw_sha256=signature, executable_sha256=build)
